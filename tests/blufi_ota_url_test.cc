#include "blufi_ota_url.h"

#include <initializer_list>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Expect(bool condition, const char* name) {
    if (condition) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

struct MemStore : BlufiOtaUrlStore {
    std::map<std::pair<std::string, std::string>, std::string> kv;
    std::vector<std::pair<std::string, std::string>> writes;

    void SetString(const char* ns, const char* key, const std::string& value) override {
        writes.push_back({ns, key});
        kv[{ns, key}] = value;
    }
};

struct Payload {
    std::string bytes;
};

Payload Utf8(const char* text) { return Payload{text}; }

Payload Bytes(std::initializer_list<unsigned char> raw) {
    Payload out;
    out.bytes.assign(raw.begin(), raw.end());
    return out;
}

bool LogLeaks(const std::string& line, const std::vector<Payload>& secret) {
    if (line.find("http") != std::string::npos) return true;
    if (line.find("://") != std::string::npos) return true;
    for (const auto& item : secret) {
        if (!item.bytes.empty() && line.find(item.bytes) != std::string::npos) return true;
    }
    return false;
}

void PrintLog(const std::string& line, const std::vector<Payload>& secret, const char* name) {
    if (LogLeaks(line, secret)) {
        Expect(false, name);
        return;
    }
    std::cout << "log " << line << "\n";
}

std::string Repeat(char c, size_t n) { return std::string(n, c); }

std::string Url(const std::string& host, const char* path) {
    return std::string("https://") + host + path;
}

BlufiOtaUrlAllow AllowAllFixtures() {
    BlufiOtaUrlAllow allow;
    allow.config_ota_url = "https://192.0.2.10/xiaolu/ota/";
    allow.config_websocket_url = "wss://robot.example.test/xiaolu/ws";
    allow.nvs_websocket_url = "";
    return allow;
}

void Accept(const Payload& payload, const std::string& stored, const char* name,
            const std::vector<Payload>& secret) {
    MemStore store;
    store.kv[{"wifi", "other"}] = "keep";
    const char* reason = "unset";
    BlufiOtaUrlAllow allow = AllowAllFixtures();
    std::string host_url;
    if (payload.bytes.size() > 8) {
        host_url = payload.bytes;
        allow.config_ota_url = host_url.c_str();
        allow.config_websocket_url = "";
    }
    const bool wrote = ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(payload.bytes.data()),
                                         payload.bytes.size(), store, allow, &reason);
    const bool one_key = store.writes.size() == 1 && store.writes[0].first == "wifi" &&
                         store.writes[0].second == "ota_url" && store.kv[{"wifi", "ota_url"}] == stored &&
                         store.kv[{"wifi", "other"}] == "keep" && store.kv.size() == 2 && reason == nullptr;
    Expect(wrote && one_key, name);
    PrintLog(BlufiOtaUrlStoredLog(), secret, name);
}

void Reject(const Payload& payload, bool had_previous, const char* name, const std::vector<Payload>& secret) {
    MemStore store;
    if (had_previous) {
        store.kv[{"wifi", "ota_url"}] = "previous";
    }
    store.kv[{"wifi", "other"}] = "keep";
    const size_t before = store.kv.size();
    const char* reason = nullptr;
    BlufiOtaUrlAllow allow = AllowAllFixtures();
    const bool wrote = ApplyBlufiOtaUrl(payload.bytes.empty() ? nullptr
                                                              : reinterpret_cast<const uint8_t*>(payload.bytes.data()),
                                         payload.bytes.size(), store, allow, &reason);
    const bool previous_ok = had_previous ? store.kv[{"wifi", "ota_url"}] == "previous"
                                          : store.kv.find({"wifi", "ota_url"}) == store.kv.end();
    Expect(!wrote && store.writes.empty() && store.kv.size() == before && store.kv[{"wifi", "other"}] == "keep" &&
               previous_ok && reason != nullptr && reason[0] != '\0',
           name);
    if (reason != nullptr) {
        PrintLog(BlufiOtaUrlRejectedLog(reason), secret, name);
    }
}

}  // namespace

int main() {
    const Payload ipv4 = Utf8("https://192.0.2.10/xiaolu/ota/");
    const Payload name = Utf8("https://robot.example.test/xiaolu/ota/");
    const Payload bare = Utf8("https://192.0.2.10/xiaolu/ota");
    const Payload http = Utf8("http://192.0.2.10/xiaolu/ota/");
    const Payload script = Utf8("javascript:alert(1)");
    const Payload bad_ip = Utf8("https://999.1.1.1/xiaolu/ota/");
    const Payload spaced = Utf8("https://192.0.2.10/xiao lu/ota/");
    const Payload query = Utf8("https://192.0.2.10/xiaolu/ota/?x=1");
    const Payload fragment = Utf8("https://192.0.2.10/xiaolu/ota/#x");
    const Payload user = Utf8("https://user@192.0.2.10/xiaolu/ota/");
    const Payload port = Utf8("https://192.0.2.10:443/xiaolu/ota/");
    const Payload other_path = Utf8("https://192.0.2.10/other");
    const Payload long_url = Utf8(Url(Repeat('a', 181), "/xiaolu/ota/").c_str());
    const Payload max_url = Utf8(Url(Repeat('b', 180), "/xiaolu/ota/").c_str());
    const Payload max_bare = Utf8(Url(Repeat('c', 181), "/xiaolu/ota").c_str());
    const Payload not_utf8 = Bytes({0xff, 0xfe});
    const std::vector<Payload> secret = {ipv4, name, bare, http, script, bad_ip, spaced, query, fragment,
                                          user, port, other_path, long_url, max_url, max_bare};

    Expect(max_url.bytes.size() == 200, "fixture of 200 characters");
    Expect(long_url.bytes.size() == 201, "fixture of 201 characters");
    Expect(max_bare.bytes.size() == 200, "fixture of 200 characters without a final slash");

    Accept(ipv4, "https://192.0.2.10/xiaolu/ota/", "ipv4 with final slash", secret);
    Accept(name, "https://robot.example.test/xiaolu/ota/", "hostname with final slash", secret);
    Accept(bare, "https://192.0.2.10/xiaolu/ota/", "ipv4 gains a final slash", secret);
    Accept(max_url, Url(Repeat('b', 180), "/xiaolu/ota/"), "200 characters stay", secret);
    Accept(max_bare, Url(Repeat('c', 181), "/xiaolu/ota/"), "200 characters gain a final slash", secret);

    Reject(Utf8(""), true, "empty keeps a previous value", secret);
    Reject(Utf8(""), false, "empty does not create a value", secret);
    Reject(http, true, "http scheme keeps a previous value", secret);
    Reject(script, false, "other scheme does not create a value", secret);
    Reject(bad_ip, true, "invalid ipv4 keeps a previous value", secret);
    Reject(spaced, true, "spaces keep a previous value", secret);
    Reject(long_url, true, "201 characters keep a previous value", secret);
    Reject(other_path, false, "other path does not create a value", secret);
    Reject(query, true, "query keeps a previous value", secret);
    Reject(fragment, false, "fragment does not create a value", secret);
    Reject(user, true, "userinfo keeps a previous value", secret);
    Reject(port, false, "port does not create a value", secret);
    Reject(not_utf8, true, "non utf-8 keeps a previous value", secret);
    const Payload leading_zero = Utf8("https://01.2.3.4/xiaolu/ota/");
    MemStore leading_store;
    const char* leading_reason = nullptr;
    BlufiOtaUrlAllow leading_allow = AllowAllFixtures();
    Expect(!ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(leading_zero.bytes.data()), leading_zero.bytes.size(),
                             leading_store, leading_allow, &leading_reason) &&
               leading_store.writes.empty() && leading_reason != nullptr &&
               std::string(leading_reason) == "host",
           "an ipv4 octet with a leading zero is rejected as host");
    Reject(Payload{}, false, "null payload does not create a value", secret);

    const Payload allowed_ota = Utf8("https://bridge.example.test/xiaolu/ota/");
    MemStore ota_store;
    BlufiOtaUrlAllow ota_allow{};
    ota_allow.config_ota_url = "https://bridge.example.test/xiaolu/ota/";
    ota_allow.config_websocket_url = "";
    ota_allow.nvs_websocket_url = "";
    const char* ota_reason = "unset";
    Expect(ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(allowed_ota.bytes.data()), allowed_ota.bytes.size(),
                            ota_store, ota_allow, &ota_reason) &&
               ota_store.kv[{"wifi", "ota_url"}] == allowed_ota.bytes && ota_reason == nullptr,
           "CONFIG_OTA_URL host is allowed");

    MemStore ws_store;
    BlufiOtaUrlAllow ws_allow{};
    ws_allow.config_ota_url = "";
    ws_allow.config_websocket_url = "wss://socket.example.test/xiaolu/ws";
    ws_allow.nvs_websocket_url = "";
    const Payload allowed_ws = Utf8("https://socket.example.test/xiaolu/ota/");
    const char* ws_reason = "unset";
    Expect(ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(allowed_ws.bytes.data()), allowed_ws.bytes.size(), ws_store,
                            ws_allow, &ws_reason) &&
               ws_store.kv[{"wifi", "ota_url"}] == allowed_ws.bytes && ws_reason == nullptr,
           "CONFIG_WEBSOCKET_URL host is allowed");

    MemStore nvs_store;
    BlufiOtaUrlAllow nvs_allow{};
    nvs_allow.config_ota_url = "";
    nvs_allow.config_websocket_url = "";
    nvs_allow.nvs_websocket_url = "wss://nvs.example.test/xiaolu/ws";
    const Payload allowed_nvs = Utf8("https://nvs.example.test/xiaolu/ota/");
    const char* nvs_reason = "unset";
    Expect(ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(allowed_nvs.bytes.data()), allowed_nvs.bytes.size(),
                            nvs_store, nvs_allow, &nvs_reason) &&
               nvs_store.kv[{"wifi", "ota_url"}] == allowed_nvs.bytes && nvs_reason == nullptr,
           "NVS websocket.url host is allowed");

    MemStore other_store;
    other_store.kv[{"wifi", "ota_url"}] = "https://stored.example.test/xiaolu/ota/";
    BlufiOtaUrlAllow other_allow{};
    other_allow.config_ota_url = "https://bridge.example.test/xiaolu/ota/";
    other_allow.config_websocket_url = "";
    other_allow.nvs_websocket_url = "";
    const Payload other_host = Utf8("https://other.example.test/xiaolu/ota/");
    const char* other_reason = nullptr;
    Expect(!ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(other_host.bytes.data()), other_host.bytes.size(),
                             other_store, other_allow, &other_reason) &&
               other_store.writes.empty() && other_reason != nullptr && std::string(other_reason) == "allow" &&
               other_store.kv[{"wifi", "ota_url"}] == "https://stored.example.test/xiaolu/ota/",
           "a host outside the allowlist is rejected");

    MemStore stored_store;
    stored_store.kv[{"wifi", "ota_url"}] = "https://stored.example.test/xiaolu/ota/";
    BlufiOtaUrlAllow stored_allow{};
    stored_allow.config_ota_url = "";
    stored_allow.config_websocket_url = "";
    stored_allow.nvs_websocket_url = "";
    const Payload stored_host = Utf8("https://stored.example.test/xiaolu/ota/");
    const char* stored_reason = nullptr;
    Expect(!ApplyBlufiOtaUrl(reinterpret_cast<const uint8_t*>(stored_host.bytes.data()), stored_host.bytes.size(),
                             stored_store, stored_allow, &stored_reason) &&
               stored_store.writes.empty() && stored_reason != nullptr && std::string(stored_reason) == "allow",
           "NVS wifi.ota_url is not an allowlist source");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "blufi_ota_url_test passed\n";
    return 0;
}
