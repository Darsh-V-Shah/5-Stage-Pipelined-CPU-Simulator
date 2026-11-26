#include <stdio.h>
#include <string.h>
#define MAX_INSTRUCTIONS 256
#define REG_COUNT 32
#define MEM_SIZE 256
#define MAX_CYCLES 200
#define MAX_LINE 256
#define PROGRAM_FILE "program.txt"
#define OP_NOP 0
#define OP_ADD 1
#define OP_SUB 2
#define OP_AND 3
#define OP_OR 4
#define OP_ADDI 5
#define OP_LW 6
#define OP_SW 7
#define OP_HALT 8
#define ALU_ADD 0
#define ALU_SUB 1
#define ALU_AND 2
#define ALU_OR 3

int registers[REG_COUNT];
int data_memory[MEM_SIZE];
int pc = 0;
int clock_cycles = 0;
int instructions_completed = 0;
int stalls_injected = 0;
int forwarding_count = 0;

typedef struct { int forward_a, forward_b, stall; } HazardSignals;
typedef struct { char op_str[10]; int opcode, rd, rs, rt, immediate; } Instruction;

Instruction instruction_memory[MAX_INSTRUCTIONS];
int instruction_count = 0;

typedef struct { int valid, pc; char op_str[10]; int opcode, rd, rs, rt, immediate; } IF_ID_Latch;
typedef struct { int valid, pc; char op_str[10]; int opcode, rd, rs, rt; int rs_val, rt_val, immediate; int mem_read, mem_write, reg_write; } ID_EX_Latch;
typedef struct { int valid, pc; char op_str[10]; int opcode, rd; int alu_result, rt_val; int mem_read, mem_write, reg_write; } EX_MEM_Latch;
typedef struct { int valid, pc; char op_str[10]; int rd, final_data, reg_write; } MEM_WB_Latch;

IF_ID_Latch if_id = {0};
ID_EX_Latch id_ex = {0};
EX_MEM_Latch ex_mem = {0};
MEM_WB_Latch mem_wb = {0};

int load_program(const char *filename) {
    FILE *f = fopen(filename, "r");
    char line[MAX_LINE], mnem[16], *hash, *p;
    int instr_count = 0, line_num = 0, len, rn, rv, mn, mv, rd, rs, rt, imm, ok;
    Instruction *in;
    if (!f) return -1;
    while (fgets(line, sizeof(line), f)) {
        line_num++;
        hash = strchr(line, '#');
        if (hash) *hash = '\0';
        len = strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r' || line[len-1] == ' ' || line[len-1] == '\t')) line[--len] = '\0';
        p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0') continue;
        if (sscanf(p, "R%d = %d", &rn, &rv) == 2) { if (rn >= 0 && rn < REG_COUNT) registers[rn] = rv; continue; }
        if (sscanf(p, "MEM[%d] = %d", &mn, &mv) == 2) { if (mn >= 0 && mn < MEM_SIZE) data_memory[mn] = mv; continue; }
        if (instr_count >= MAX_INSTRUCTIONS) { printf("  Warning: too many instructions, skipping line %d\n", line_num); continue; }
        in = &instruction_memory[instr_count];
        in->opcode = in->rd = in->rs = in->rt = in->immediate = 0;
        in->op_str[0] = '\0';
        ok = 0;
        if (sscanf(p, "ADDI R%d , R%d , %d", &rd, &rs, &imm) == 3) { strcpy(in->op_str, "ADDI"); in->opcode = OP_ADDI; in->rd = rd; in->rs = rs; in->immediate = imm; ok = 1; }
        else if (sscanf(p, "ADD R%d , R%d , R%d", &rd, &rs, &rt) == 3) { strcpy(in->op_str, "ADD"); in->opcode = OP_ADD; in->rd = rd; in->rs = rs; in->rt = rt; ok = 1; }
        else if (sscanf(p, "SUB R%d , R%d , R%d", &rd, &rs, &rt) == 3) { strcpy(in->op_str, "SUB"); in->opcode = OP_SUB; in->rd = rd; in->rs = rs; in->rt = rt; ok = 1; }
        else if (sscanf(p, "AND R%d , R%d , R%d", &rd, &rs, &rt) == 3) { strcpy(in->op_str, "AND"); in->opcode = OP_AND; in->rd = rd; in->rs = rs; in->rt = rt; ok = 1; }
        else if (sscanf(p, "OR R%d , R%d , R%d", &rd, &rs, &rt) == 3) { strcpy(in->op_str, "OR"); in->opcode = OP_OR; in->rd = rd; in->rs = rs; in->rt = rt; ok = 1; }
        else if (sscanf(p, "LW R%d , %d ( R%d )", &rd, &imm, &rs) == 3) { strcpy(in->op_str, "LW"); in->opcode = OP_LW; in->rd = rd; in->rs = rs; in->immediate = imm; ok = 1; }
        else if (sscanf(p, "SW R%d , %d ( R%d )", &rt, &imm, &rs) == 3) { strcpy(in->op_str, "SW"); in->opcode = OP_SW; in->rt = rt; in->rs = rs; in->immediate = imm; ok = 1; }
        else if (sscanf(p, "%15s", mnem) == 1) {
            if (strcmp(mnem, "NOP") == 0) { strcpy(in->op_str, "NOP"); in->opcode = OP_NOP; ok = 1; }
            else if (strcmp(mnem, "HALT") == 0) { strcpy(in->op_str, "HALT"); in->opcode = OP_HALT; ok = 1; }
        }
        if (ok) instr_count++;
        else printf("  Warning: line %d not understood: '%s'\n", line_num, p);
    }
    fclose(f);
    return instr_count;
}

void fetch_stage() {
    if (pc < instruction_count) {
        Instruction instr = instruction_memory[pc];
        if_id.valid = 1; if_id.pc = pc;
        strcpy(if_id.op_str, instr.op_str);
        if_id.opcode = instr.opcode;
        if_id.rd = instr.rd; if_id.rs = instr.rs; if_id.rt = instr.rt;
        if_id.immediate = instr.immediate;
        pc++;
    } else if_id.valid = 0;
}

void decode_stage() {
    if (!if_id.valid) { id_ex.valid = 0; return; }
    id_ex.valid = 1; id_ex.pc = if_id.pc;
    strcpy(id_ex.op_str, if_id.op_str);
    id_ex.opcode = if_id.opcode;
    id_ex.rd = if_id.rd; id_ex.rs = if_id.rs; id_ex.rt = if_id.rt;
    id_ex.immediate = if_id.immediate;
    id_ex.rs_val = registers[if_id.rs];
    id_ex.rt_val = registers[if_id.rt];
    id_ex.mem_read = (if_id.opcode == OP_LW);
    id_ex.mem_write = (if_id.opcode == OP_SW);
    id_ex.reg_write = (if_id.opcode == OP_ADD || if_id.opcode == OP_SUB ||
                       if_id.opcode == OP_AND || if_id.opcode == OP_OR ||
                       if_id.opcode == OP_ADDI || if_id.opcode == OP_LW);
}

int alu(int a, int b, int op) {
    if (op == ALU_ADD) return a + b;
    if (op == ALU_SUB) return a - b;
    if (op == ALU_AND) return a & b;
    if (op == ALU_OR)  return a | b;
    return b;
}

void execute_stage(HazardSignals hazards, int fwd_mem_value) {
    int operand_a, operand_b;
    if (!id_ex.valid) { ex_mem.valid = 0; return; }
    ex_mem.valid = 1; ex_mem.pc = id_ex.pc;
    strcpy(ex_mem.op_str, id_ex.op_str);
    ex_mem.opcode = id_ex.opcode;
    ex_mem.rd = id_ex.rd; ex_mem.rt_val = id_ex.rt_val;
    ex_mem.mem_read = id_ex.mem_read;
    ex_mem.mem_write = id_ex.mem_write;
    ex_mem.reg_write = id_ex.reg_write;
    operand_a = id_ex.rs_val;
    if (hazards.forward_a == 1) { operand_a = ex_mem.alu_result; forwarding_count++; }
    else if (hazards.forward_a == 2) { operand_a = fwd_mem_value; forwarding_count++; }
    operand_b = id_ex.rt_val;
    if (hazards.forward_b == 1) { operand_b = ex_mem.alu_result; forwarding_count++; }
    else if (hazards.forward_b == 2) { operand_b = fwd_mem_value; forwarding_count++; }
    if (id_ex.opcode == OP_ADDI || id_ex.opcode == OP_LW || id_ex.opcode == OP_SW) operand_b = id_ex.immediate;
    switch (id_ex.opcode) {
        case OP_ADD: case OP_ADDI: ex_mem.alu_result = alu(operand_a, operand_b, ALU_ADD); break;
        case OP_SUB: ex_mem.alu_result = alu(operand_a, operand_b, ALU_SUB); break;
        case OP_AND: ex_mem.alu_result = alu(operand_a, operand_b, ALU_AND); break;
        case OP_OR:  ex_mem.alu_result = alu(operand_a, operand_b, ALU_OR); break;
        case OP_LW: case OP_SW: ex_mem.alu_result = alu(operand_a, operand_b, ALU_ADD); break;
        default: ex_mem.alu_result = 0; break;
    }
}

void memory_stage() {
    if (!ex_mem.valid) { mem_wb.valid = 0; return; }
    mem_wb.valid = 1; mem_wb.pc = ex_mem.pc;
    strcpy(mem_wb.op_str, ex_mem.op_str);
    mem_wb.rd = ex_mem.rd;
    mem_wb.reg_write = ex_mem.reg_write;
    if (ex_mem.mem_read) mem_wb.final_data = data_memory[ex_mem.alu_result];
    else if (ex_mem.mem_write) { data_memory[ex_mem.alu_result] = ex_mem.rt_val; mem_wb.final_data = 0; }
    else mem_wb.final_data = ex_mem.alu_result;
}

void writeback_stage() {
    if (!mem_wb.valid) return;
    if (mem_wb.reg_write && mem_wb.rd != 0) registers[mem_wb.rd] = mem_wb.final_data;
    instructions_completed++;
}

HazardSignals evaluate_hazards(IF_ID_Latch if_l, ID_EX_Latch id_l, EX_MEM_Latch ex_l, MEM_WB_Latch wb_l) {
    HazardSignals h = {0, 0, 0};
    int need_rs, need_rt;
    if (id_l.valid && id_l.mem_read && id_l.rd != 0 && if_l.valid) {
        need_rs = (if_l.opcode == OP_ADD || if_l.opcode == OP_SUB || if_l.opcode == OP_AND ||
                   if_l.opcode == OP_OR || if_l.opcode == OP_ADDI || if_l.opcode == OP_LW || if_l.opcode == OP_SW);
        need_rt = (if_l.opcode == OP_ADD || if_l.opcode == OP_SUB || if_l.opcode == OP_AND || if_l.opcode == OP_OR);
        if ((need_rs && if_l.rs == id_l.rd) || (need_rt && if_l.rt == id_l.rd)) h.stall = 1;
    }
    if (id_l.valid && ex_l.valid && ex_l.reg_write && ex_l.rd != 0 && !ex_l.mem_read) {
        if (ex_l.rd == id_l.rs) h.forward_a = 1;
        if (ex_l.rd == id_l.rt) h.forward_b = 1;
    }
    if (id_l.valid && wb_l.valid && wb_l.reg_write && wb_l.rd != 0) {
        if (h.forward_a == 0 && wb_l.rd == id_l.rs) h.forward_a = 2;
        if (h.forward_b == 0 && wb_l.rd == id_l.rt) h.forward_b = 2;
    }
    return h;
}

void tick(void) {
    int saved_fwd_mem = mem_wb.final_data;
    int wb_rd_display = mem_wb.valid ? mem_wb.rd : 0;
    HazardSignals hazards = evaluate_hazards(if_id, id_ex, ex_mem, mem_wb);
    writeback_stage();
    memory_stage();
    execute_stage(hazards, saved_fwd_mem);
    if (hazards.stall) {
        stalls_injected++;
        printf("[HAZARD] Load-Use Hazard detected! Injecting pipeline stall (Bubble).\n");
        id_ex.valid = 0;
    } else { decode_stage(); fetch_stage(); }
    printf(" [IF]  %s\n",   if_id.valid  ? if_id.op_str  : "Idle/Bubble");
    printf(" [ID]  %s\n",   id_ex.valid  ? id_ex.op_str  : "Idle/Bubble");
    printf(" [EX]  %s (FwdA: %d, FwdB: %d)\n", ex_mem.valid ? ex_mem.op_str : "Idle", hazards.forward_a, hazards.forward_b);
    printf(" [MEM] %s\n",   mem_wb.valid ? mem_wb.op_str : "Idle");
    printf(" [WB]  Active Rd: R%d\n", wb_rd_display);
}

char timeline[MAX_INSTRUCTIONS][MAX_CYCLES];

void format_full(Instruction instr, char *buf) {
    if (instr.opcode == OP_ADD)       sprintf(buf, "ADD  R%d, R%d, R%d", instr.rd, instr.rs, instr.rt);
    else if (instr.opcode == OP_SUB)  sprintf(buf, "SUB  R%d, R%d, R%d", instr.rd, instr.rs, instr.rt);
    else if (instr.opcode == OP_AND)  sprintf(buf, "AND  R%d, R%d, R%d", instr.rd, instr.rs, instr.rt);
    else if (instr.opcode == OP_OR)   sprintf(buf, "OR   R%d, R%d, R%d", instr.rd, instr.rs, instr.rt);
    else if (instr.opcode == OP_ADDI) sprintf(buf, "ADDI R%d, R%d, %d", instr.rd, instr.rs, instr.immediate);
    else if (instr.opcode == OP_LW)   sprintf(buf, "LW   R%d, %d(R%d)", instr.rd, instr.immediate, instr.rs);
    else if (instr.opcode == OP_SW)   sprintf(buf, "SW   R%d, %d(R%d)", instr.rt, instr.immediate, instr.rs);
    else if (instr.opcode == OP_NOP)  sprintf(buf, "NOP");
    else if (instr.opcode == OP_HALT) sprintf(buf, "HALT");
    else sprintf(buf, "?");
}

void timeline_reset(void) {
    int i, c;
    for (i = 0; i < MAX_INSTRUCTIONS; i++) for (c = 0; c < MAX_CYCLES; c++) timeline[i][c] = '.';
}

void timeline_record(int wb_pc, int stall_happened) {
    int c = clock_cycles - 1;
    if (c < 0 || c >= MAX_CYCLES) return;
    if (stall_happened) { if (if_id.valid) timeline[if_id.pc][c] = 'S'; }
    else {
        if (if_id.valid) timeline[if_id.pc][c] = 'I';
        if (id_ex.valid) timeline[id_ex.pc][c] = 'D';
    }
    if (ex_mem.valid) timeline[ex_mem.pc][c] = 'E';
    if (mem_wb.valid) timeline[mem_wb.pc][c] = 'M';
    if (wb_pc >= 0) timeline[wb_pc][c] = 'W';
}

void timeline_print(void) {
    int i, c;
    char buf[32];
    printf("\n========================================\n");
    printf("           PIPELINE TIMELINE            \n");
    printf("========================================\n");
    printf("%-18s ", "Instruction");
    for (c = 0; c < clock_cycles; c++) printf("|%2d ", c + 1);
    printf("|\n");
    printf("------------------");
    for (c = 0; c < clock_cycles; c++) printf("+---");
    printf("+\n");
    for (i = 0; i < instruction_count; i++) {
        format_full(instruction_memory[i], buf);
        printf("%-18s ", buf);
        for (c = 0; c < clock_cycles; c++) printf("| %c ", timeline[i][c]);
        printf("|\n");
    }
    printf("\nLegend: I=Fetch  D=Decode  E=Execute  M=Memory  W=WriteBack  S=Stall  .=Idle\n");
    printf("========================================\n");
}

void print_nonzero_registers(void) {
    int r, printed = 0;
    for (r = 0; r < REG_COUNT; r++) {
        if (registers[r] != 0) {
            printf("R%-2d: %-6d", r, registers[r]);
            if (++printed % 4 == 0) printf("\n");
        }
    }
    if (printed % 4 != 0) printf("\n");
    if (printed == 0) printf("(all registers are zero)\n");
}

void print_nonzero_memory(void) {
    int m, printed = 0;
    for (m = 0; m < MEM_SIZE; m++) {
        if (data_memory[m] != 0) {
            printf("mem[%-3d]: %-6d", m, data_memory[m]);
            if (++printed % 3 == 0) printf("\n");
        }
    }
    if (printed % 3 != 0) printf("\n");
    if (printed == 0) printf("(all memory words are zero)\n");
}

int main() {
    int i, loaded, wb_pc_before_tick, stalls_before, stall_happened;
    for (i = 0; i < REG_COUNT; i++) registers[i] = 0;
    for (i = 0; i < MEM_SIZE; i++) data_memory[i] = 0;
    for (i = 0; i < MAX_INSTRUCTIONS; i++) instruction_memory[i].opcode = 0;
    printf("\n========================================\n");
    printf("     PIPELINE SIMULATOR (FILE INPUT)    \n");
    printf("========================================\n");
    printf("\n[LOADING PROGRAM FROM '%s']\n", PROGRAM_FILE);
    loaded = load_program(PROGRAM_FILE);
    if (loaded < 0) {
        printf("  ERROR: could not open '%s'.\n", PROGRAM_FILE);
        printf("  Make sure the file exists in the same folder as the executable.\n");
        return 1;
    }
    if (loaded == 0) { printf("  ERROR: no instructions loaded from '%s'.\n", PROGRAM_FILE); return 1; }
    instruction_count = loaded;
    printf("  Loaded %d instruction(s).\n", instruction_count);
    printf("----------------------------------------\n");
    timeline_reset();
    printf("\n[INITIAL HARDWARE STATE BEFORE RUN]\n");
    printf("Registers:\n");
    print_nonzero_registers();
    printf("Data Memory:\n");
    print_nonzero_memory();
    printf("----------------------------------------\n");
    while (clock_cycles < MAX_CYCLES &&
           (if_id.valid || id_ex.valid || ex_mem.valid || mem_wb.valid || clock_cycles == 0)) {
        clock_cycles++;
        printf("\n----------------------------------------\n");
        printf("Clock Cycle: %d\n", clock_cycles);
        wb_pc_before_tick = mem_wb.valid ? mem_wb.pc : -1;
        stalls_before = stalls_injected;
        tick();
        stall_happened = (stalls_injected > stalls_before);
        timeline_record(wb_pc_before_tick, stall_happened);
    }
    printf("\n========================================\n");
    printf("          SIMULATION SUMMARY            \n");
    printf("========================================\n");
    printf("Total Clock Cycles:       %d\n", clock_cycles);
    printf("Instructions Completed:   %d\n", instructions_completed);
    printf("Pipeline Stalls Injected: %d\n", stalls_injected);
    printf("Forwarding Events Used:   %d\n", forwarding_count);
    printf("\nFinal Register States (non-zero only):\n");
    print_nonzero_registers();
    printf("\nFinal Data Memory States (non-zero only):\n");
    print_nonzero_memory();
    printf("========================================\n");
    timeline_print();
    return 0;
}
