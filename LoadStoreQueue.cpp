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
    if (entries.empty()) return;

    LSQEntry& head = entries.front();
    if (head.memory_done) return;

    //compute address if base is ready but address not yet computed
    if (!head.executed) {
        if (!head.base_ready) return; // base reg not resolved yet
        head.address_value = head.base_reg_value + head.offset;
        head.executed = true;
        head.cycles_remaining = latency-2; // start counting latency from next cycle
        //return;

    }

    if(head.cycles_remaining > 0) {
        head.cycles_remaining--;
        return; // still waiting for memory access to complete
     }

    //loads can read memory and broadcast immediately
    if (head.op == OpCode::LW) {
        bool exc = (head.address_value < 0 || head.address_value >= (int)Memory.size());
        int val = exc ? 0 : Memory[head.address_value];
        cdb.addResult(Result{head.rob_tag, false, val, false, 0, exc});
        head.memory_done = true;
        entries.pop_front();
    }

    // stores: once address and data are both ready, broadcast to ROB so it can commit
    else if (head.op == OpCode::SW) {
        if (!head.data_ready) return; //store data not resolved yet
        // Broadcast on CDB so ROB entry gets readybit=true and can commit
        cdb.addResult(Result{head.rob_tag, false, 0, false, 0, false});
        head.memory_done = true;      // signal to ROB that this store is ready to commit
    }
}

// called by ROB commit stage for stores only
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