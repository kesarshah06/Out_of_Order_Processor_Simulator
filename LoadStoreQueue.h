#pragma once
#include <deque>
#include "Basics.h"
#include "ExecutionUnit.h"

struct LSQEntry {
    OpCode op;
    int rob_tag;

    // Address computation
    bool address_ready = false;
    int  address_value = 0;
    int  base_reg_tag  = -1;   // RAT tag for base register (if not ready)
    bool base_ready    = false;
    int  base_reg_value = 0;   // value of base register (if ready)
    int  offset        = 0;    // immediate offset

    // Store data (SW only)
    bool data_ready    = false;
    int  data_value    = 0;
    int  data_tag      = -1;   // RAT tag for store data (if not ready)

    bool executed      = false; // address computed in executeLSQCycle
    bool memory_done  = false; // has completed memory access 
    int cycles_remaining = -1;
    bool fwd_penalty_applied = false;
};

class LoadStoreQueue {
public:
    LoadStoreQueue(const ProcessorConfig& cfg);
    std::deque<LSQEntry> entries;
    int latency;
    int rs_size;

    // Dependency capture
    void capture_LSQ(Result res);
    void captureFromCDB_LSQ(const CommonDataBus& cdb);

    // Core cycle — only head can execute if address ready
    void executeLSQCycle(CommonDataBus& cdb, std::vector<int>& Memory);

    // Called by ROB at commit for stores
    void commitStore(std::vector<int>& Memory);

    // Queue management
    bool addToLSQ(OpCode op, int rob_tag,
        int base_val, bool base_ready, int base_tag,
        int offset,
        int data_val, bool data_ready, int data_tag);
    bool hasFreeEntry() const;
    bool isEmpty() const;
    void decrementTags(); // decrement tags in LSQ entries at commit when head is removed
    void flush(); // flush the LSQ 

    void debugPrint();
};