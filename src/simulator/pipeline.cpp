#include "riscv/pipeline.h"
#include <stdio.h>

namespace {
bool validAddress(uint32_t address) {
    return address >= 496 && address <= 1000 && address % 4 == 0;
}
void fail(Pipeline& p, const char* message) {
    fprintf(stderr, "%s\n", message);
    p.failed = p.finished = p.machine.halted = true;
}
// stop at the newest writer, even when its result is not ready.
// register data dependency only happens if older instruction actually writes a register
// either rs in consumer is same as rd of producer
// if rs is either 0 or it isnt the producer's rd return, no pt checking
// The first matching writer supplies this operand, even if an older load exists.
const PipelineSlot* producer(const PipelineSlot slots[], uint8_t reg, int first, int& stage) {
    if (!reg) return NULL;
    for (stage = first; stage <= DS_STAGE; ++stage)
        if (slots[stage].valid && slots[stage].instruction.writesRd() && slots[stage].instruction.rd == reg)
            return &slots[stage];
    return NULL;
}
// Store data is needed in DF, while its address is needed in EX.
// check if instruction currently in ID depends on a load
bool loadHold(const PipelineSlot slots[]) {
    if (!slots[ID_STAGE].valid) return false;
    const Instruction& i = slots[ID_STAGE].instruction;
    for (int operand = 0; operand < 2; ++operand) {
        if (!(operand == 0 ? i.readsRs1() : i.readsRs2())) continue;
        int stage = 0;
        const PipelineSlot* source = producer(slots, operand == 0 ? i.rs1 : i.rs2, RF_STAGE, stage);
        // from id, ex use is two cycles away; store data is needed in df.
        int untilUse = operand == 1 && i.op == Operation::SW ? 3 : 2;
        if (source && source->instruction.op == Operation::LW && stage + untilUse <= DS_STAGE) return true;
    }
    return false;
}
// report a dependency as soon as the consumer reaches ID
void detect(Pipeline& p, const PipelineSlot slots[]) {
    if (!slots[ID_STAGE].valid) return;
    const Instruction& i = slots[ID_STAGE].instruction;
    for (int operand = 0; operand < 2; ++operand) {
        if (!(operand == 0 ? i.readsRs1() : i.readsRs2())) continue;
        uint8_t reg = operand == 0 ? i.rs1 : i.rs2;
        int stage = 0;
        const PipelineSlot* source = producer(slots, reg, RF_STAGE, stage);
        if (!source) continue;
        DependencyEvent& event = p.detected[p.detectedCount++];
        event.producer = source->instruction; event.consumer = i; event.reg = reg;
    }
}
// check if producer output is loaded or calc with ALU
// pass in the value to be forwarded to the consumer
void transfer(Pipeline& p, PipelineSlot& consumer, int32_t& operand, uint8_t reg,
              const PipelineSlot& source, ForwardPath path) {
    operand = source.instruction.op == Operation::LW ? source.loadedData : source.aluResult;
    ForwardEvent& event = p.forwarded[p.forwardedCount++];
    event.producer = source.instruction; event.consumer = consumer.instruction;
    event.reg = reg; event.path = path;
    ++p.forwardingByPath[path];
    p.forwardedThisCycle[path] |= 1u << reg;
}
// if producer is not valid, result not ready or producer nva write, no forwarding
// check if 3 of the older instruction (since they have not been written back yet) has a result need by the instruction entering EX
bool exOperand(Pipeline& p, PipelineSlot& consumer, int32_t& operand, uint8_t reg) {
    int stage = 0;
    const PipelineSlot* source = producer(p.stages, reg, EX_STAGE, stage);
    if (!source) return true;
    if (!source->resultReady) { fail(p, "operand unavailable in ex"); return false; }
    ForwardPath path = stage == EX_STAGE ? EX_DF_TO_RF_EX : stage == DF_STAGE ? DF_DS_TO_RF_EX : DS_WB_TO_RF_EX;
    transfer(p, consumer, operand, reg, *source, path);
    return true;
}
}

// in this function:
// 1. read old pipeline state
// 2. determine writes, memory actions, forwarding hazards, and branch results for this cycle
// 3. build next pipeline state
// 4. replace old state and increment cycle count
// STAGE_COUNT is enum, its int value is 8
void Pipeline::step() {
    if (finished || machine.halted) return;
    detectedCount = forwardedCount = 0;
    hasStalledInstruction = false;
    for (int n = 0; n < FORWARD_PATH_COUNT; ++n) forwardedThisCycle[n] = 0;
    // state being build for the end of the cycle
    PipelineSlot next[STAGE_COUNT];
    for (int n = IS_STAGE; n < STAGE_COUNT; ++n) next[n] = stages[n - 1];
    const bool hold = loadHold(stages);

    // wb is visible to rf in this cycle. other bypasses read old latches only.
    // WB can update the register file in this cycle.
    // since second stage of data fetch is done, can writeback to register
    PipelineSlot& wb = next[WB_STAGE];
    if (wb.valid && wb.instruction.writesRd())
        machine.registers[wb.instruction.rd] = wb.instruction.op == Operation::LW ? wb.loadedData : wb.aluResult;
    machine.registers[0] = 0;
    // execution done, forward any needed sw data from older instructions
    PipelineSlot& df = next[DF_STAGE];
    if (df.valid && df.instruction.op == Operation::SW && !df.storeDataReady) {
        int stage = 0;
        const PipelineSlot* source = producer(stages, df.instruction.rs2, DF_STAGE, stage);
        if (!source || !source->resultReady) { fail(*this, "store data unavailable in df"); return; }
        transfer(*this, df, df.b, df.instruction.rs2, *source,
                 stage == DF_STAGE ? DF_DS_TO_EX_DF : DS_WB_TO_EX_DF);
        df.storeDataReady = true;
    }
    // move from DF to DS, and access memory depending on whether sw or lw
    PipelineSlot& ds = next[DS_STAGE];
    if (ds.valid && (ds.instruction.op == Operation::LW || ds.instruction.op == Operation::SW)) {
        if (!validAddress(ds.effectiveAddress)) { fail(*this, "invalid memory address"); return; }
        if (ds.instruction.op == Operation::LW) {
            const auto found = machine.memory.find(ds.effectiveAddress);
            ds.loadedData = found == machine.memory.end() ? 0 : found->second;
            // resultReady for LW after DS completes memory read - IMPT
            ds.resultReady = true;
        } else machine.memory[ds.effectiveAddress] = ds.b;
    }

    bool redirect = false;
    PipelineSlot& ex = next[EX_STAGE];
    if (ex.valid) {
        const Instruction& i = ex.instruction;
        if (i.readsRs1() && !exOperand(*this, ex, ex.a, i.rs1)) return;
        if (i.readsRs2() && i.op != Operation::SW && !exOperand(*this, ex, ex.b, i.rs2)) return;
        if (i.op == Operation::SW) {
            int stage = 0;
            const PipelineSlot* source = producer(stages, i.rs2, EX_STAGE, stage);
            ex.storeDataReady = source == NULL;
            // capture a departing producer now; otherwise store data waits for df.
            if (source && stage == DS_STAGE && source->resultReady) {
                transfer(*this, ex, ex.b, i.rs2, *source, DS_WB_TO_RF_EX);
                ex.storeDataReady = true;
            }
        }
        // targeted addr calc: PC = (rs1 + imm) & ~1
        // target is the address of the next instruction to fetch, immediate can be 4,
        // but if its a branch can be different
        ex.controlTarget = i.op == Operation::JALR
            ? (static_cast<uint32_t>(ex.a) + static_cast<uint32_t>(i.immediate)) & ~1u
            : i.address + static_cast<uint32_t>(i.immediate);
        switch (i.op) {
            // This code runs in EX, and at EX, LW would have alr calculated memory address
            case Operation::LW: case Operation::SW:
                ex.effectiveAddress = static_cast<uint32_t>(ex.a) + static_cast<uint32_t>(i.immediate); break;
            case Operation::BEQ: redirect = ex.a == ex.b; break;
            case Operation::BNE: redirect = ex.a != ex.b; break;
            case Operation::BLT: redirect = ex.a < ex.b; break;
            case Operation::BGE: redirect = ex.a >= ex.b; break;
            // JAL is Jump and Link
            case Operation::JAL: case Operation::JALR:
                redirect = true; ex.aluResult = static_cast<int32_t>(i.address + 4); ex.resultReady = true; break;
            case Operation::RET: case Operation::NOP: break;
            case Operation::INVALID: fail(*this, "invalid instruction"); return;
            default: ex.aluResult = calculateAluResult(i, ex.a, ex.b); ex.resultReady = true; break;
        }
    }
    // branch was resolved in EX, cancel the four younger stages
    // here we decide whether to redirect pipeline because of a taken branch/jump or not
    // the following cancels 4 younger instructions (they are in RF, ID, IS, IF) by inserting bubbles
    // then sets the PC to target and adds four branch stalls
    if (redirect) {
        if (!validAddress(ex.controlTarget) || machine.instructions.count(ex.controlTarget) == 0) {
            fail(*this, "invalid branch or jump target"); return;
        }
        // older control flow wins over a younger hold or speculative ret.
        machine.pc = ex.controlTarget; fetchStopped = false;
        for (int n = IF_STAGE; n <= RF_STAGE; ++n) { next[n] = PipelineSlot(); next[n].stall = true; }
        branchStalls += 4; machine.stalls += 4;
    } else {
        if (hold) {
            for (int n = IF_STAGE; n <= ID_STAGE; ++n) next[n] = stages[n];
            next[RF_STAGE] = PipelineSlot(); next[RF_STAGE].stall = true;
            stalledInstruction = stages[ID_STAGE].instruction; hasStalledInstruction = true;
            ++loadStalls; ++machine.stalls;
        }
        if (next[ID_STAGE].valid && next[ID_STAGE].instruction.op == Operation::RET) {
            fetchStopped = true; next[IF_STAGE] = PipelineSlot(); next[IS_STAGE] = PipelineSlot();
        }
        if (!hold && !fetchStopped) {
            const auto found = machine.instructions.find(machine.pc);
            if (found != machine.instructions.end()) {
                next[IF_STAGE].valid = true; next[IF_STAGE].instruction = found->second;
                next[IF_STAGE].npc = machine.pc + 4; machine.pc += 4;
            } else if (!((stages[IF_STAGE].valid && stages[IF_STAGE].instruction.op == Operation::RET) ||
                         (stages[IS_STAGE].valid && stages[IS_STAGE].instruction.op == Operation::RET))) {
                fail(*this, "no instruction at fetch address"); return;
            }
        }
    }
    PipelineSlot& rf = next[RF_STAGE];
    if (rf.valid) {
        const Instruction& i = rf.instruction;
        rf.a = i.readsRs1() ? machine.registers[i.rs1] : 0;
        rf.b = i.readsRs2() ? machine.registers[i.rs2] : 0;
    }
    if (!redirect) detect(*this, next);
    for (int n = 0; n < STAGE_COUNT; ++n) stages[n] = next[n];
    ++machine.cycles;
    // RET ends the program after its WB cycle has completed.
    if (wb.valid && wb.instruction.op == Operation::RET) finished = machine.halted = true;
}

// original notes for the previous helper layout and timing are kept below.
// these describe the old implementation, not the current latch schedule.
// static if these functions are private, and another source file cannot define another of this functions
// first tells the function which source operand it is checking, Rs1 or Rs2
// we skip forwarding if the consumer either does not read OR the operand has already received a forwarded value
// try to forward rs1 and rs2.
// writesRD just checks if we wrote any result to slot.
// Helpers are private to this file; pipeline.h needs no changes.
// Newest producer first. Stores forward only their address operand here.
// slot just dereferences to next[EX_STAGE]
// next[DF_STAGE] is instruction that just completed EX
// next[DS_STAGE] is instruction completing memory access
// next[WB_STAGE] is instruction writing its result to a register this cycle
// Preserve the original timing: apply control redirects on EX -> DF.
// complete the pending fetch while RET moves into decode
// here we are declaring old PipelineSlot + new PipelineSlot
// snapshot before cycle updates
// advance older stages first so their results are available for forwarding
// next[DF_stage] contains instruction that just moved from EX to DF
// checks if branch
// no branch simply execute
