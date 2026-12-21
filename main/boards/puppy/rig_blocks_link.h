#pragma once

#include <stddef.h>
#include <stdint.h>

// Same value as NimBLE's BLE_HS_CONN_HANDLE_NONE. rig_blocks_ble.cc checks that.
inline constexpr uint16_t kRigBlocksConnNone = 0xffff;

// NimBLE fills these while the GATT table is registered, before the link
// accepts traffic. Later reads of the handles go through the link mutex.
uint16_t* RigBlocksRxHandleSlot();
uint16_t* RigBlocksTxHandleSlot();

void RigBlocksLinkOnStart();
void RigBlocksLinkSetAccepting(bool accepting);
void RigBlocksLinkSetConn(uint16_t conn);
void RigBlocksLinkClearConn();

bool RigBlocksLinkAccepting();
bool RigBlocksLinkAcceptsWrite(uint16_t attr_handle);
bool RigBlocksLinkSubscribed(uint16_t attr_handle, int cur_notify);

// True when seq is new. Records it so a second caller skips the same motion.
bool RigBlocksLinkClaimSeq(unsigned seq);

// Copies conn and tx when the link can notify. Does not hold the mutex
// after it returns.
bool RigBlocksLinkSnapshot(uint16_t* conn, uint16_t* tx);

// Drains pending REPL bytes. The notify callback runs with the link mutex
// released, so it may call ble_gatts_notify_custom (which takes NimBLE's
// host lock) and it may re-enter the link setters.
using RigBlocksNotifyFn = int (*)(uint16_t conn, uint16_t tx, const uint8_t* data, size_t len,
                                  void* user);
void RigBlocksFlush(RigBlocksNotifyFn notify, void* user);

// True when this thread can take the link mutex. Notify must observe that:
// holding the mutex across NimBLE would invert lock order with a GAP/GATT
// callback that already owns the host lock.
bool RigBlocksLinkMutexAvailable();
