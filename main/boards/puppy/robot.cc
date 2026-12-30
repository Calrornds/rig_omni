#include "robot.h"
#include "dog_move.h"
#include "lulu_ble.h"
#include "imu.h"
#include <atomic>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <driver/uart.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "robot_action.h"
#include "application.h"
#include "board.h"
#include "display.h"
#include "display_emotion.h"
#include "settings.h"
#include "boot_click_suppress.h"
#include "zero_pos_store.h"
#include "factory_store.h"

static const char* TAG = "ROBOT";

uint16_t zero_buffer_default[MOTOR_NUM] = {2400,600,2400,600,1500};
uint16_t motor_speed = 0;
uint8_t Action_ID = 0;

uint8_t LoadActionId() {
    return __atomic_load_n(&Action_ID, __ATOMIC_ACQUIRE);
}

void StoreActionId(uint8_t value) {
    __atomic_store_n(&Action_ID, value, __ATOMIC_RELEASE);
}
uint8_t actionLoop_FLAG = 0;
float vx = 0.0;
float vyaw = 0.0;
int calibrate_mode = 0;
static BootClickSuppress g_suppress_boot_click;

static uint32_t BootClickNowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

void SuppressNextBootClick() {
    ArmBootClickSuppress(&g_suppress_boot_click, BootClickNowMs());
}

void ClearSuppressedBootClickOnPress() {
    ClearBootClickSuppressOnPress(&g_suppress_boot_click, LoadCalibrateMode() == 1, BootClickNowMs());
}

bool ConsumeSuppressedBootClick() {
    return ConsumeBootClickSuppress(&g_suppress_boot_click, BootClickNowMs());
}

int LoadCalibrateMode() {
    return __atomic_load_n(&calibrate_mode, __ATOMIC_ACQUIRE);
}

void StoreCalibrateMode(int value) {
    __atomic_store_n(&calibrate_mode, value, __ATOMIC_RELEASE);
}

uint8_t LoadMotorLoad(int index) {
    return __atomic_load_n(&motor[index].Load, __ATOMIC_ACQUIRE);
}

void StoreMotorLoad(int index, uint8_t value) {
    __atomic_store_n(&motor[index].Load, value, __ATOMIC_RELEASE);
}
int init_flag = 0;
int control_mode = 0; //0为移动模式，1为直接控制角度模式
uint8_t isIMUInit = 0;
float q_head = 0.0;
float l_p[][5] = {{3*PI/4.0, 3*PI/4.0, 3*PI/4.0, 3*PI/4.0, PI/4.0},
                  {-PI/4.0, -PI/4.0, -PI/4.0, -PI/4.0, PI/4.0},
                  {-PI/4.0, 3*PI/4.0,  3*PI/4.0, -PI/4.0, PI/4.0},
                  {3*PI/4.0, -PI/4.0,  -PI/4.0, 3*PI/4.0, PI/4.0}};
float angle1 = 0.0;
float angle2 = 0.0;
float angle3 = 0.0;
float angle4 = 0.0;
float angle5 = 0.0;

void set_action_loop_flag(uint8_t flag){
    if(flag==1){
        StoreActionId(1);
        actionLoop_FLAG = 1;
    }else{
        StoreActionId(255);
        actionLoop_FLAG = 0;
    }
}

static bool ApplyZeroPosData(const uint32_t* data) {
    if (!ZeroPosBlockValid(data, MOTOR_NUM)) {
        return false;
    }
    for (int i = 0; i < MOTOR_NUM; i++) {
        motor[i].ZeroPos = data[i];
    }
    return true;
}

static bool SaveZeroPosNvs(const uint32_t* data) {
    Settings settings("cal", true);
    std::string blob(reinterpret_cast<const char*>(data), sizeof(uint32_t) * MOTOR_NUM);
    return settings.SetBlob("zero", blob);
}

static void DropStaleZeroPosNvs() {
    Settings settings("cal", true);
    settings.EraseKey("zero");
}

static bool SaveZeroPosFlash(const uint32_t* data) {
    esp_err_t err = esp_flash_erase_region(NULL, FLASH_ZERO_POS_ADDR, 4096);
    if (err != ESP_OK) {
        printf("Failed to erase zero position flash region");
        return false;
    }
    err = esp_flash_write(NULL, data, FLASH_ZERO_POS_ADDR, sizeof(uint32_t) * MOTOR_NUM);
    if (err != ESP_OK) {
        printf("Failed to write zero position to flash");
        return false;
    }
    return true;
}

void WriteZeroPos(){
    uint32_t data[MOTOR_NUM];
    for(int i=0;i<MOTOR_NUM;i++){
        data[i] = motor[i].FbPos;
        printf("write zeropos [%d]: %d\r\n", i, motor[i].FbPos);
    }
    if (!ZeroPosBlockValid(data, MOTOR_NUM)) {
        printf("Rejected zero position outside 200 to 2800");
        auto display = Board::GetInstance().GetDisplay();
        if (display != nullptr) {
            display->ShowNotification("Calibration rejected");
        }
        return;
    }
    for(int i=0;i<MOTOR_NUM;i++){
        motor[i].ZeroPos = data[i];
    }
    const bool nvs_saved = SaveZeroPosNvs(data);
    if (!nvs_saved) {
        printf("Failed to write zero position to NVS");
    }
    if (ZeroPosShouldDropStaleNvs(nvs_saved)) {
        DropStaleZeroPosNvs();
    }
    if (!SaveZeroPosFlash(data)) {
        printf("Failed to write zero position to flash");
    }
}

bool ReadZeroPos(){
    uint32_t fab_data[MOTOR_NUM] = {0};
    uint32_t nvs_data[MOTOR_NUM] = {0};
    uint32_t flash_data[MOTOR_NUM] = {0};
    bool fab_valid = false;
    bool nvs_valid = false;
    bool flash_valid = false;
    std::string blob;
    if (FactoryStoreReadBlob("cal", "zero", &blob) && blob.size() == sizeof(fab_data)) {
        memcpy(fab_data, blob.data(), sizeof(fab_data));
        fab_valid = ZeroPosBlockValid(fab_data, MOTOR_NUM);
    }
    esp_err_t err = esp_flash_read(NULL, flash_data, FLASH_ZERO_POS_ADDR, sizeof(flash_data));
    if (err == ESP_OK) {
        flash_valid = ZeroPosBlockValid(flash_data, MOTOR_NUM);
    }
    const bool factory_ready = FactoryStoreReady();
    const bool migrated = FactoryStoreMigrated();
    if (!factory_ready || !migrated) {
        Settings settings("cal", false);
        if (settings.GetBlob("zero", &blob) && blob.size() == sizeof(nvs_data)) {
            memcpy(nvs_data, blob.data(), sizeof(nvs_data));
            nvs_valid = ZeroPosBlockValid(nvs_data, MOTOR_NUM);
        }
    }
    switch (ChooseFactoryZeroPosSource(factory_ready, migrated, fab_valid, flash_valid, nvs_valid)) {
        case FactoryZeroPosSource::Factory:
            if (!ApplyZeroPosData(fab_data)) {
                return false;
            }
            if (ZeroPosFlashNeedsRewrite(fab_valid, flash_valid,
                                         ZeroPosBlocksEqual(fab_data, flash_data, MOTOR_NUM))) {
                SaveZeroPosFlash(fab_data);
            }
            return true;
        case FactoryZeroPosSource::Nvs:
            if (!ApplyZeroPosData(nvs_data)) {
                return false;
            }
            if (ZeroPosFlashNeedsRewrite(nvs_valid, flash_valid,
                                         ZeroPosBlocksEqual(nvs_data, flash_data, MOTOR_NUM))) {
                SaveZeroPosFlash(nvs_data);
            }
            return true;
        case FactoryZeroPosSource::Flash:
            if (!ApplyZeroPosData(flash_data)) {
                return false;
            }
            SaveZeroPosNvs(flash_data);
            return true;
        case FactoryZeroPosSource::None:
            for(int i=0;i<MOTOR_NUM;i++){
                motor[i].ZeroPos = zero_buffer_default[i];
            }
            return false;
    }
    return false;
}

void InitZeroPos(){
    bool res;
    res = ReadZeroPos();
    for(int i=0;i<MOTOR_NUM;i++){
        motor[i].ID = i+1;
        StoreMotorLoad(i, 0);
    }
    if(res){
        // 已标定，启用舵机
        for(int i=0;i<MOTOR_NUM;i++){
            StoreMotorLoad(i, 1);
        }
    }else{
        // 未标定，让舵机回到中位并禁用
        printf("Device not calibrated, entering calibration mode\n");
        short mid_pos[] = {1500, 1500, 1500, 1500, 1500};
        vTaskDelay(pdMS_TO_TICKS(500));
        StoreCalibrateMode(1);
        for(int i=0; i<10; i++){
            SetMotorAngle(mid_pos, 0);
            vTaskDelay(pdMS_TO_TICKS(200));
        }
        EnableAllMotor(0);
        // 不阻塞，标定等待在 CheckCalibration 中进行
    }
    init_flag = 1;
}

void move(){
    float ratio = 0.0;
    float step = 0.0;
    static float pace_t = 0.0;
    int x_index = 0;
    int yaw_index = 2;
    if(pace_t > 2.0*PI){
        pace_t = 0.0;
    }
    // pace_t += 0.077;
    pace_t += 0.085;
    step = sqrt(vx*vx+vyaw*vyaw);

    if(vx>0){
        x_index = 0;
    }else{
        x_index = 1;
    }
    if(vyaw>0){
        yaw_index = 3;
    }else{
        yaw_index = 2;
    }

    if(control_mode == 0){
        if(abs(vx)>15 || abs(vyaw)>15){
            ratio = abs(vx)/(abs(vx) + abs(vyaw));
            motor[0].DesPos = motor[0].ZeroPos - 700 + (short)(step*cos(pace_t + ratio*l_p[x_index][0] + (1-ratio)*l_p[yaw_index][0]));
            motor[1].DesPos = motor[1].ZeroPos + 700 + (short)(step*cos(pace_t + ratio*l_p[x_index][1] + (1-ratio)*l_p[yaw_index][1]));
            motor[2].DesPos = motor[2].ZeroPos - 700 - (short)(step*cos(pace_t + ratio*l_p[x_index][2] + (1-ratio)*l_p[yaw_index][2]));
            motor[3].DesPos = motor[3].ZeroPos + 700 - (short)(step*cos(pace_t + ratio*l_p[x_index][3] + (1-ratio)*l_p[yaw_index][3]));
            motor[4].DesPos = motor[4].ZeroPos + (short)(200.0*cos(pace_t + ratio*l_p[x_index][4] + (1-ratio)*l_p[yaw_index][4]));
            // motor[4].DesPos = motor[4].ZeroPos + (short)(step*1.5*cos(pace_t + ratio*l_p[x_index][4] + (1-ratio)*l_p[yaw_index][4]));
        }else{
            motor[0].DesPos = motor[0].ZeroPos - 550;
            motor[1].DesPos = motor[1].ZeroPos + 550;
            motor[2].DesPos = motor[2].ZeroPos - 550;
            motor[3].DesPos = motor[3].ZeroPos + 550;
            motor[4].DesPos = motor[4].ZeroPos;
        }
    }else{
        set_motor_angle(angle1, angle2, angle3, angle4, angle5);
    }

}

void detect_triple_click() {
    static int click_count = 0;
    static uint32_t first_click_time = 0;
    static bool button_pressed = false;

    int level = gpio_get_level(GPIO_NUM_0);
    uint32_t current_time = esp_timer_get_time() / 1000;

    if (level == 0 && !button_pressed) {
        button_pressed = true;
        if (click_count == 0) {
            first_click_time = current_time;
            click_count = 1;
        } else {
            if (current_time - first_click_time <= 1000) {
                click_count++;

                if (click_count >= 3) {
                    auto display = Board::GetInstance().GetDisplay();
                    if (LoadCalibrateMode() == 0) {
                        // 进入标定模式：舵机归中并禁用
                        ESP_LOGI("ROBOT", "Triple click: Enter calibration mode");
                        StoreCalibrateMode(1);
                        Board::GetInstance().ReleaseWakeForEmotion();
                        // 显示标定模式表情
                        if (display) {
                            display->SetEmotion("calibration");
                        }
                        short mid_pos[] = {1500, 1500, 1500, 1500, 1500};
                        for (int i = 0; i < 10; i++) {
                            SetMotorAngle(mid_pos, 0);
                            vTaskDelay(pdMS_TO_TICKS(200));
                        }
                        EnableAllMotor(0);
                    } else {
                        // 退出标定模式：保存零点并启用舵机
                        ESP_LOGI("ROBOT", "Triple click: Exit calibration mode");
                        WriteZeroPos();
                        EnableAllMotor(1);
                        SuppressNextBootClick();
                        while (gpio_get_level(GPIO_NUM_0) == 0) {
                            vTaskDelay(pdMS_TO_TICKS(20));
                        }
                        StoreCalibrateMode(0);
                        ApplyDisplayEmotion(display, "neutral");
                    }
                    click_count = 0;
                    first_click_time = 0;
                }
            } else {
                click_count = 1;
                first_click_time = current_time;
            }
        }
    }

    if (level == 1 && button_pressed) {
        button_pressed = false;
    }

    if (click_count > 0 && (current_time - first_click_time) > 1000) {
        click_count = 0;
        first_click_time = 0;
    }
}

//Custom Servo Control Function - You can add your own servo commands here
void robot_control() {
    if(init_flag == 0){
        return;
    }
    static uint32_t counter = 0;
    static uint32_t counter2 = 0;
    static uint8_t read_id = 1;
    short angle[5] = {0};
    counter++;
    counter2++;

    if(LoadActionId()==0){
        move();
    }else{
        if(counter2%5 == 1||counter2%5 == 3){
            robot_action();
        }
    }
    for(int i=0;i<5;i++){
        angle[i] = motor[i].DesPos;
    }
    if(LoadCalibrateMode() == 0){
        SetMotorAngle(angle, motor_speed);
    }
    vTaskDelay(pdMS_TO_TICKS(1));
    if(counter2%20 == 0){
        detect_triple_click();
    }

    if(counter%50 == 0){
        ReadMotorState(read_id);
        counter = 0;
        read_id++;
        if(read_id > MOTOR_NUM){
            read_id = 1;
        }

        // 每分钟读一次电池电压（1200 个周期 × 50ms = 60s）
        static int voltage_counter_puppy = 0;
        if (++voltage_counter_puppy % 1200 == 0) {
            ReadServoVoltage(1);
        }
    }
}

// 将 0~255 映射到 [min, max]
static int from_order_range(uint8_t b, int min, int max) {
    return min + (int)b * (max - min) / 255;
}

// LULU BLE 遥控协议解析入口
// data: 一次 GATT 写入的完整帧（APP 侧按遥控协议打包）
void lulu_ble_on_rx_bytes(const uint8_t* data, size_t len) {
    if (!data || len < 7) {
        return;
    }

    // 查找帧头 55 00
    size_t i = 0;
    while (i + 1 < len && !(data[i] == 0x55 && data[i + 1] == 0x00)) {
        ++i;
    }
    if (i + 1 >= len) {
        return;
    }

    const uint8_t* frame = &data[i];
    size_t remaining = len - i;
    if (remaining < 7) {
        return;
    }

    uint8_t length = frame[2];
    if (length > remaining) {
        // 不完整帧，丢弃
        return;
    }

    uint8_t order = frame[3];
    const uint8_t* payload = &frame[4];
    size_t payload_len = length - 7;
    if (4 + payload_len + 3 > remaining) {
        return;
    }

    uint8_t checksum = frame[4 + payload_len];
    uint8_t tail0    = frame[4 + payload_len + 1];
    uint8_t tail1    = frame[4 + payload_len + 2];

    if (tail0 != 0x00 || tail1 != 0xAA) {
        return;
    }

    // 校验和：LENGTH + ORDER + PAYLOAD 所有字节
    uint32_t sum = length + order;
    for (size_t j = 0; j < payload_len; ++j) {
        sum += payload[j];
    }
    sum &= 0xFF;
    if (checksum != (uint8_t)(0xFF - sum)) {
        return;
    }

    // 处理读命令 (ORDER_READ = 0x02)
    if (order == 0x02) {
        if (payload_len < 1) return;
        uint8_t addr = payload[0];
        ESP_LOGI("ROBOT_BLE", "Read command: addr=0x%02X", addr);

        // 构建响应帧: 55 00 LENGTH READ_READBACK(0x12) ADDR DATA... CHECKSUM 00 AA
        uint8_t resp[32];
        size_t resp_len = 0;

        if (addr == 0x07) {
            // versionNumber: 返回版本字符串，如 "L-1.0.0"
            const char* version = "L-1.0.0";
            size_t ver_len = strlen(version);

            // 帧格式: 55 00 LENGTH ORDER ADDR DATA... CHECKSUM 00 AA
            // LENGTH = 整帧长度 = 2 + 1 + 1 + 1 + ver_len + 1 + 2 = 8 + ver_len
            resp[0] = 0x55;
            resp[1] = 0x00;
            resp[2] = 8 + ver_len;  // LENGTH = 整帧长度
            resp[3] = 0x12;         // READ_READBACK
            resp[4] = addr;
            memcpy(&resp[5], version, ver_len);

            // 计算校验和
            uint32_t s = resp[2] + resp[3] + resp[4];
            for (size_t j = 0; j < ver_len; j++) s += resp[5 + j];
            resp[5 + ver_len] = (uint8_t)(0xFF - (s & 0xFF));
            resp[6 + ver_len] = 0x00;
            resp[7 + ver_len] = 0xAA;
            resp_len = 8 + ver_len;
        } else if (addr == 0x01) {
            // battery: 返回电池电量 (0-100)
            resp[0] = 0x55;
            resp[1] = 0x00;
            resp[2] = 8;    // LENGTH
            resp[3] = 0x12; // READ_READBACK
            resp[4] = addr;
            resp[5] = 100;  // 电池电量 100%
            uint32_t s = resp[2] + resp[3] + resp[4] + resp[5];
            resp[6] = (uint8_t)(0xFF - (s & 0xFF));
            resp[7] = 0x00;
            resp[8] = 0xAA;
            resp_len = 9;
        } else {
            // 其他地址返回 0
            resp[0] = 0x55;
            resp[1] = 0x00;
            resp[2] = 8;
            resp[3] = 0x12;
            resp[4] = addr;
            resp[5] = 0x00;
            uint32_t s = resp[2] + resp[3] + resp[4] + resp[5];
            resp[6] = (uint8_t)(0xFF - (s & 0xFF));
            resp[7] = 0x00;
            resp[8] = 0xAA;
            resp_len = 9;
        }

        if (resp_len > 0) {
            ESP_LOGI("ROBOT_BLE", "Sending response: len=%d, data=%02X %02X %02X %02X %02X...",
                     resp_len, resp[0], resp[1], resp[2], resp[3], resp[4]);
            lulu_ble_send(resp, resp_len);
        }
        return;
    }

    // 处理写命令 (0x00/0x01)
    if (order != 0x00 && order != 0x01) {
        return;
    }

    if (payload_len < 2) {
        return;
    }

    uint8_t addr  = payload[0];
    uint8_t value = payload[1];

    switch (addr) {
    case 0x30: { // speedVx: 前后速度
        int v = from_order_range(value, -100, 100);
        DogMoveYield(&vx, &vyaw, true, (float)v, false, 0.0f);
        control_mode = 0; // 使用步态控制
        break;
    }
    case 0x32: { // speedVyaw: 原地转向速度
        int w = from_order_range(value, -100, 100);
        DogMoveYield(&vx, &vyaw, false, 0.0f, true, (float)w);
        control_mode = 0;
        break;
    }
    case 0x3E: { // action: 动作编号
        uint8_t act = value;
        if (act == 0x00) {
            // 停止所有动作，回到默认姿态
            Clear_State(2);
        } else if (act == 0x0F) {
            // Reset 动作，同样视为完全复位
            Clear_State(2);
        } else {
            StoreActionId(act);
            // 停止行走速度，让动作更清晰
            DogMoveCancel(&vx, &vyaw);
            control_mode = 0;
        }
        break;
    }
    default:
        // 其他地址暂不处理，保留给后续扩展
        break;
    }
}
