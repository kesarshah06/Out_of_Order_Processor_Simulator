#include "LoadStoreQueue.h"

LoadStoreQueue::LoadStoreQueue(const ProcessorConfig& cfg) {
    entries.clear();
    RS_LSQ.resize(cfg.lsq_rs_size);
    latency = cfg.mem_lat;
}

bool LoadStoreQueue::hasFreeEntry() const {
    return entries.size() < static_cast<size_t>(rs_size);
}

bool LoadStoreQueue::isEmpty() const {
    return entries.empty();
}

void LoadStoreQueue::executeLSQCycle(CommonDataBus& cdb) {
    if (entries.empty()) return;
    
    LSQEntry& head = entries.front();
    if (head.executed) return;  // already computed address, waiting for memoryCycle
    if (!head.base_ready) return;  // base register not resolved yet, stall
    
    // For SW, data must also be ready before we can proceed
    if (head.op == OpCode::SW && !head.data_ready) return;
    
    // Compute effective address
    head.address_value = head.base_reg_value + head.offset;
    
    // Bounds check
    if (head.address_value < 0 || head.address_value >= 1024) {
        cdb.addResult(Result{head.rob_tag, false, 0, false, 0, true});
        head.executed = true;
        entries.pop_front();
        return;
    }
    
    head.executed = true;  // address computed, ready for memoryCycle
}

void LoadStoreQueue::commitStore(std::vector<int>& Memory) {
    // ROB at commit for store instructions
    if (entries.empty()) return;

    LSQEntry& head = entries.front();
    if (head.op == OpCode::SW && head.memory_done) {
    Memory[head.address_value] = head.data_value;
    entries.pop_front();
    }
}

void LoadStoreQueue::capture_LSQ(Result res) {
    for (auto& slot : RS_LSQ) {
        if (!slot.busy) continue;
        if (!slot.src1_ready && slot.src1_tag == res.tag) {
            slot.src1_value = res.value;
            slot.src1_ready = true;
            }
            if (!slot.src2_ready && slot.src2_tag == res.tag) {
                slot.src2_value = res.value;
                slot.src2_ready = true;
            }
    }
    // after updating RS_LSQ slots iterate entries:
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

    if (RS_LSQ.size() >= rs_size) {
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

    entries.push_back(newEntry);
    return true;
}

void LoadStoreQueue::processMemoryCycle(std::vector<int>& Memory, CommonDataBus& cdb) {
    if (entries.empty()) return;

    LSQEntry& head = entries.front();
    if (!head.executed) return;      // address not computed yet, stall
    if (head.memory_done) return;    // already processed this cycle

    if (head.op == OpCode::LW) {
        int val = Memory[head.address_value];
        cdb.addResult(Result{head.rob_tag, false, val, false, 0, false});
        head.memory_done = true;
        entries.pop_front();         // load is fully done after broadcast
    } 
    else if (head.op == OpCode::SW) {
        head.memory_done = true;     // signal ROB this store is ready to commit
        // ROB calls commitStore() — that's where memory write and pop happen
    }
}

