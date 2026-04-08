#include "LoadStoreQueue.h"

LoadStoreQueue::LoadStoreQueue(const ProcessorConfig& cfg) {
    entries.clear();
    rs_size = cfg.lsq_rs_size;
    latency = cfg.mem_lat;
}

bool LoadStoreQueue::hasFreeEntry() const {
    return entries.size() < static_cast<size_t>(rs_size);
}

bool LoadStoreQueue::isEmpty() const {
    return entries.empty();
}

void LoadStoreQueue::executeLSQCycle(CommonDataBus& cdb, std::vector<int>& Memory) {
    bool older_started_this_cycle = false;

    for (size_t i = 0; i < entries.size(); ++i) {
        LSQEntry& e = entries[i];
        if (e.memory_done) continue;

        // Address-compute step: only one entry may start per cycle,
        // and younger entries must wait until the next cycle.
        if (!e.executed) {
            if (!e.base_ready || (e.op == OpCode::SW && !e.data_ready)) {
                // This entry is blocking; younger entries can still tick
                // their already-in-progress countdowns, but cannot START.
                older_started_this_cycle = true;
                continue;
            }
            if (older_started_this_cycle) {
                // An older entry just started this cycle — we wait.
                continue;
            }

            int target_addr = e.base_reg_value + e.offset;
            bool clash = false;
            // Check for store-to-load forwarding clash
            if (e.op == OpCode::LW) {
                for (size_t j = 0; j < i; ++j) {
                    if (entries[j].op == OpCode::SW && entries[j].executed && entries[j].address_value == target_addr) {
                        clash = true;
                        break;
                    }
                }
            }

            if (clash && !e.fwd_penalty_applied) {
                e.fwd_penalty_applied = true;
                older_started_this_cycle = true; // This entry takes the "start slot" but just for the penalty bubble
                continue;
            }

            e.address_value = target_addr;
            e.executed = true;
            e.cycles_remaining = latency - 1;
            older_started_this_cycle = true;
            continue;
        }

        // Already executing — just tick down
        e.cycles_remaining--;
        if (e.cycles_remaining > 0) continue;

        // Final cycle — same as before
        if (e.op == OpCode::LW) {
            int val = 0;
            bool forwarded = false;
            for (size_t j = i; j-- > 0; ) {
                LSQEntry& older = entries[j];
                if (older.op == OpCode::SW && older.executed &&
                    older.address_value == e.address_value) {
                    val = older.data_value;
                    forwarded = true;
                    break;
                }
            }
            if (!forwarded) {
                bool exc = (e.address_value < 0 ||
                            e.address_value >= (int)Memory.size());
                val = exc ? 0 : Memory[e.address_value];
                cdb.addResult(Result{e.rob_tag, false, val, false, 0, exc});
            } else {
                cdb.addResult(Result{e.rob_tag, false, val, false, 0, false});
            }
            e.memory_done = true;
        }
        else if (e.op == OpCode::SW) {
            if (!e.data_ready) continue; // wait for store data before marking done
            cdb.addResult(Result{e.rob_tag, false, 0, false, 0, false});
            e.memory_done = true;
        }
    }

    // Erase completed LWs
    for (auto it = entries.begin(); it != entries.end(); ) {
        if (it->memory_done && it->op == OpCode::LW) it = entries.erase(it);
        else ++it;
    }
}

void LoadStoreQueue::commitStore(std::vector<int>& Memory) {
    if (entries.empty()) return;
    LSQEntry& head = entries.front();
    if (head.op == OpCode::SW && head.memory_done && head.data_ready) {
        Memory[head.address_value] = head.data_value;
        entries.pop_front();
    }
}

void LoadStoreQueue::capture_LSQ(Result res) {
    for (auto& e : entries) {
        if (!e.base_ready && e.base_reg_tag == res.tag) {
            e.base_reg_value = res.value;
            e.base_ready = true;
        }
        if (!e.data_ready && e.data_tag == res.tag) {
            e.data_value = res.value;
            e.data_ready = true;
        }
    }
}

void LoadStoreQueue::captureFromCDB_LSQ(const CommonDataBus& cdb) {
    for (const Result& res : cdb.getResults()) {
        capture_LSQ(res);
    }
}

bool LoadStoreQueue::addToLSQ(OpCode op, int rob_tag,
    int base_val, bool base_ready, int base_tag,
    int offset,
    int data_val, bool data_ready, int data_tag) {

    if (entries.size() >= rs_size) {
        return false; // LSQ full, stall
    }

    LSQEntry newEntry;
    newEntry.op = op;
    newEntry.rob_tag = rob_tag;
    newEntry.base_reg_value = base_val;
    newEntry.base_ready   = base_ready;
    newEntry.base_reg_tag = base_ready ? -1 : base_tag;
    newEntry.offset = offset;
    newEntry.data_value = data_val;
    newEntry.data_ready = data_ready;
    newEntry.data_tag = data_ready ? -1 : data_tag;
    newEntry.fwd_penalty_applied = false;
  
    entries.push_back(newEntry);
    return true;
}

void LoadStoreQueue::decrementTags() {
    for (auto& entry : entries) {
        if (entry.rob_tag > 0)      entry.rob_tag--;
        if (entry.base_reg_tag > 0) entry.base_reg_tag--;
        if (entry.data_tag > 0)     entry.data_tag--;
    }
}

void LoadStoreQueue::flush() {
    entries.clear();
}

void LoadStoreQueue::debugPrint() {
    for (auto& e : entries) {
        std::cout << "[rob=" << e.rob_tag
                  << (e.op == OpCode::LW ? " LW" : " SW");
        if (e.base_ready) std::cout << " base=" << e.base_reg_value;
        else              std::cout << " base=ROB[" << e.base_reg_tag << "]";
        std::cout << "+off=" << e.offset;
        if (e.op == OpCode::SW) {
            if (e.data_ready) std::cout << " data=" << e.data_value;
            else              std::cout << " data=ROB[" << e.data_tag << "]";
        }
        if (e.executed)    std::cout << " addr=" << e.address_value;
        if (e.memory_done) std::cout << " DONE";
        std::cout << "] ";
    }
    std::cout << "\n";
}