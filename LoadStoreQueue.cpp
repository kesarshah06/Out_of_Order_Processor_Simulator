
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


void LoadStoreQueue::executeLSQCycle(CommonDataBus& cdb, std::vector<int>& Memory, std::vector<ROBEntry>& ROB) {
    bool older_started_this_cycle = false;

    for (auto& e : entries) e.just_finished = false;
    for (size_t i = 0; i < entries.size(); ++i) {
        LSQEntry& e = entries[i];
        if (e.memory_done) continue;

        // Only one entry may START per cycle (in-order issue)
        if (!e.executed) {
            // If operands are not ready, block younger entries 
            if (!e.base_ready || (e.op == OpCode::SW && !e.data_ready)) {
                older_started_this_cycle = true;  // barrier: nothing younger can start
                continue;
            }
            if (older_started_this_cycle) {
                // An older entry already started this cycle; wait
                continue;
            }

            int target_addr = e.base_reg_value + e.offset;
            e.address_value = target_addr;
            e.executed = true;
            e.cycles_remaining = latency;   // single-decrement: decrement once at end of this cycle
            older_started_this_cycle = true;
        }

        // Decrement countdown
        e.cycles_remaining--;
        if (e.cycles_remaining > 0) continue;

        // Memory access completes this cycle
        if (e.op == OpCode::LW) {
            int val = 0;
            bool forwarded = false;

            // 1. Prefer forwarding from a younger-but-older SW entry in the LSQ
            //    (SW still in LSQ, i.e., not yet committed to memory)
            for (size_t j = i; j-- > 0; ) {
                LSQEntry& older = entries[j];
                if (older.op == OpCode::SW && older.executed &&
                    older.address_value == e.address_value && older.data_ready) {
                    val = older.data_value;
                    forwarded = true;
                    break;
                }
            }

            // 2. Forward from a committed-but-un-retired SW in the ROB
            //    (SW left the LSQ; ROB still has store_address/store_value)
            if (!forwarded) {
                uint64_t best_id = 0;
                bool found_rob = false;
                for (int k = 0; k < (int)ROB.size(); ++k) {
                    if (ROB[k].unique_id >= e.unique_id) continue;
                    if (ROB[k].op == OpCode::SW && ROB[k].readybit &&
                        ROB[k].store_address == e.address_value &&
                        ROB[k].unique_id > best_id) {
                        best_id = ROB[k].unique_id;
                        val = ROB[k].store_value;
                        found_rob = true;
                    }
                }
                if (found_rob) forwarded = true;
            }

            // 3. Fall back to memory (SW already committed to memory)
            if (!forwarded) {
                bool exc = (e.address_value < 0 || e.address_value >= (int)Memory.size());
                val = exc ? 0 : Memory[e.address_value];
                cdb.addResult(Result{e.rob_tag, false, val, false, 0, exc});
            } else {
                cdb.addResult(Result{e.rob_tag, false, val, false, 0, false});
            }

            // Pending capture for LSQ entries waiting on this LW's tag (1-cycle ALU delay)
            pending_captures.push_back({e.rob_tag, val});
            e.memory_done = true;
            e.just_finished = true;
        }
        else if (e.op == OpCode::SW) {
            if (!e.data_ready) continue;   // wait for store data

            // Set store address/value in ROB for LW forwarding from ROB path
            if (e.rob_tag < (int)ROB.size()) {
                ROB[e.rob_tag].store_address = e.address_value;
                ROB[e.rob_tag].store_value   = e.data_value;
            }
            // Broadcast the address so ROB captures store_address in reg_value too
            cdb.addResult(Result{e.rob_tag, false, e.address_value, false, 0, false});
            e.memory_done = true;
            e.just_finished = true;
        }
    }

    // Erase completed LW entries from LSQ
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

bool LoadStoreQueue::addToLSQ(OpCode op, int rob_tag, uint64_t unique_id,
    int base_val, bool base_ready, int base_tag,
    int offset,
    int data_val, bool data_ready, int data_tag) {

    if (entries.size() >= rs_size) {
        return false; // lsq is full so stalls
    }

    LSQEntry newEntry;
    newEntry.op = op;
    newEntry.rob_tag = rob_tag;
    newEntry.unique_id = unique_id;
    newEntry.base_reg_value = base_val;
    newEntry.base_ready   = base_ready;
    newEntry.base_reg_tag = base_ready ? -1 : base_tag;
    newEntry.offset = offset;
    newEntry.data_value = data_val;
    newEntry.data_ready = data_ready;
    newEntry.data_tag = data_ready ? -1 : data_tag;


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