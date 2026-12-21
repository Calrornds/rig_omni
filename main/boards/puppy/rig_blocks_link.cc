#include "rig_blocks_link.h"

#include "rig_repl.h"

#include <mutex>

namespace {

std::mutex g_link_mu;
bool g_accepting = false;
uint16_t g_conn_handle = kRigBlocksConnNone;
uint16_t g_rx_handle = 0;
uint16_t g_tx_handle = 0;
unsigned g_applied_seq = 0;

bool ReadyLocked(uint16_t* conn, uint16_t* tx) {
    if (!g_accepting || g_conn_handle == kRigBlocksConnNone || g_tx_handle == 0) {
        return false;
    }
    if (conn != nullptr) {
        *conn = g_conn_handle;
    }
    if (tx != nullptr) {
        *tx = g_tx_handle;
    }
    return true;
}

}  // namespace

uint16_t* RigBlocksRxHandleSlot() {
    return &g_rx_handle;
}

uint16_t* RigBlocksTxHandleSlot() {
    return &g_tx_handle;
}

void RigBlocksLinkOnStart() {
    std::lock_guard<std::mutex> lock(g_link_mu);
    g_accepting = true;
    g_applied_seq = 0;
}

void RigBlocksLinkSetAccepting(bool accepting) {
    std::lock_guard<std::mutex> lock(g_link_mu);
    g_accepting = accepting;
}

void RigBlocksLinkSetConn(uint16_t conn) {
    std::lock_guard<std::mutex> lock(g_link_mu);
    g_conn_handle = conn;
}

void RigBlocksLinkClearConn() {
    std::lock_guard<std::mutex> lock(g_link_mu);
    g_conn_handle = kRigBlocksConnNone;
}

bool RigBlocksLinkAccepting() {
    std::lock_guard<std::mutex> lock(g_link_mu);
    return g_accepting;
}

bool RigBlocksLinkAcceptsWrite(uint16_t attr_handle) {
    std::lock_guard<std::mutex> lock(g_link_mu);
    return g_accepting && attr_handle == g_rx_handle;
}

bool RigBlocksLinkSubscribed(uint16_t attr_handle, int cur_notify) {
    std::lock_guard<std::mutex> lock(g_link_mu);
    return g_accepting && cur_notify && attr_handle == g_tx_handle;
}

bool RigBlocksLinkClaimSeq(unsigned seq) {
    std::lock_guard<std::mutex> lock(g_link_mu);
    if (seq == g_applied_seq) {
        return false;
    }
    g_applied_seq = seq;
    return true;
}

bool RigBlocksLinkSnapshot(uint16_t* conn, uint16_t* tx) {
    std::lock_guard<std::mutex> lock(g_link_mu);
    return ReadyLocked(conn, tx);
}

void RigBlocksFlush(RigBlocksNotifyFn notify, void* user) {
    uint8_t buf[244];
    for (;;) {
        uint16_t conn = kRigBlocksConnNone;
        uint16_t tx = 0;
        if (!RigBlocksLinkSnapshot(&conn, &tx)) {
            RigReplDiscardPending();
            return;
        }
        size_t n = RigReplDrain(buf, sizeof(buf));
        if (n == 0) {
            return;
        }
        uint16_t again_conn = kRigBlocksConnNone;
        uint16_t again_tx = 0;
        if (!RigBlocksLinkSnapshot(&again_conn, &again_tx) || again_conn != conn ||
            again_tx != tx) {
            RigReplDiscardPending();
            return;
        }
        if (notify == nullptr || notify(conn, tx, buf, n, user) != 0) {
            RigReplDiscardPending();
            return;
        }
    }
}

bool RigBlocksLinkMutexAvailable() {
    for (int i = 0; i < 8; ++i) {
        if (g_link_mu.try_lock()) {
            g_link_mu.unlock();
            return true;
        }
    }
    return false;
}
