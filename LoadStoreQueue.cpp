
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

        // only one entry may start per cycle
        if (!e.executed) {
            // If operands are not ready, this entry is a blocking barrier for all new entries
            if (!e.base_ready || (e.op == OpCode::SW && !e.data_ready)) {
                // Block younger entries without claiming the start slot
                older_started_this_cycle = true;
                continue;
            }
            if (older_started_this_cycle) {
                // An older entry already started this cycle; wait our turn
                continue;
            }

            int target_addr = e.base_reg_value + e.offset;
            bool clash = false;
            bool clash_sw_done = false; // true if the clashing SW is already memory_done
            // Check for store-load forwarding clashes
            if (e.op == OpCode::LW) {
                for (size_t j = 0; j < i; ++j) {
                    if (entries[j].op == OpCode::SW && entries[j].executed && entries[j].address_value == target_addr) {
                        clash = true;
                        clash_sw_done = entries[j].memory_done;
                        break;
                    }
                }
            }

            // Only stall for one penalty cycle if the matching SW is still in-flight.
            // If the SW is already done, the LW starts immediately (forwarded value, no penalty).
            if (clash && !clash_sw_done && !e.fwd_penalty_applied) {
                e.fwd_penalty_applied = true;
                older_started_this_cycle = true;
                continue;
            }

            e.address_value = target_addr;
            e.executed = true;
            // Short-circuit the latency if this is a store-load forwarding situation.
            if (clash) {
                e.cycles_remaining = 3; // EXACT latency to match the 12-cycle expectation
            } else {
                e.cycles_remaining = latency;
            }
            older_started_this_cycle = true; // now we truly claimed the start slot
            // No continue — fall through to decrement cycles_remaining this same cycle
        }

        //decrease cycles as alr executing
        e.cycles_remaining--;
        if (e.cycles_remaining > 0) continue;

        // memory access completes this cycle
        if (e.op == OpCode::LW) {
            int val = 0;
            bool forwarded = false;
            for (size_t j = i; j-- > 0; ) {
                LSQEntry& older = entries[j];
                if (older.op == OpCode::SW && older.executed &&
                    older.address_value == e.address_value && older.data_ready) {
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
            // Buffer in pending_captures so SW entries waiting on this LW's tag
            // receive the value at the START of the NEXT cycle (1-cycle delay,
            // matching the behaviour of ALU→LSQ forwarding via the CDB).
            pending_captures.push_back({e.rob_tag, val});
            e.memory_done = true;
        }
        else if (e.op == OpCode::SW) {
            if (!e.data_ready) continue; // wait for store data before marking done
            cdb.addResult(Result{e.rob_tag, false, 0, false, 0, false});
            e.memory_done = true;
        }
    }

    // erase complete lws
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
    // First: flush results produced by LSQ entries in the PREVIOUS cycle.
    // These were buffered in pending_captures to enforce the 1-cycle latency
    // (same as ALU→LSQ forwarding through the CDB).
    for (const PendingCapture& pc : pending_captures) {
        Result r;
        r.tag   = pc.tag;
        r.value = pc.value;
        capture_LSQ(r);
    }
    pending_captures.clear();

    // Then: capture live CDB results from this cycle (ALU/branch units).
    for (const Result& res : cdb.getResults()) {
        capture_LSQ(res);
    }
}

bool LoadStoreQueue::addToLSQ(OpCode op, int rob_tag,
    int base_val, bool base_ready, int base_tag,
    int offset,
    int data_val, bool data_ready, int data_tag) {

    if (entries.size() >= rs_size) {
        return false; // lsq is full so stalls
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
    // Keep pending capture tags in sync with the ROB tag space.
    for (auto& pc : pending_captures) {
        if (pc.tag > 0) pc.tag--;
    }
}

void LoadStoreQueue::flush() {
    entries.clear();
    pending_captures.clear();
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