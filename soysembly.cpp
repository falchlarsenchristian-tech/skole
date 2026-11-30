
#include <iostream>
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <string>

// ==========================================
// INSTRUCTIONS
// ==========================================

enum Opcode
{
    NOP,
    MOV,
    MOVI,
    ADD,
    ADDI,
    SUB,
    SUBI,
    MULTI,
    AND,
    OR,
    XOR,
    NOT,
    CMP,
    CMPI,
    LOAD,
    STORE,
    JMP,
    JZ,
    JNZ,
    JG,
    JL,
    PUSH,
    POP,
    CALL,
    RET,
    HLT
};

// Condition flags
enum
{
    N,
    Z,
    P
};

// ==========================================
// CONSTANTS
// ==========================================

constexpr uint16_t RAM_SIZE = 65535;
constexpr uint16_t STACK_TOP = 0xFFFF;
constexpr uint16_t STACK_BASE = 0xF000;

// ==========================================
// CPU
// ==========================================

struct CPU
{
    std::array<int16_t, 8> r{};

    uint16_t pc = 0;
    uint16_t sp = STACK_TOP;
    uint16_t ir = 0;

    bool cc[3] = {false, true, false};

    bool running = true;
};

struct RAM
{
    std::array<int16_t, RAM_SIZE> mem{};

    uint16_t mar = 0;
    int16_t mdr = 0;
};

CPU cpu;
RAM ram;

// ==========================================
// INSTRUCTION DECODING
// ==========================================

int getOpcode(uint16_t ir)
{
    return (ir >> 11) & 0x1F;
}

int getReg(uint16_t ir)
{
    return (ir >> 8) & 0x07;
}

int getReg2(uint16_t ir)
{
    return (ir >> 5) & 0x07;
}

// Unsigned immediate: 0 to 255
uint8_t getImmediate(uint16_t ir)
{
    return static_cast<uint8_t>(ir & 0xFF);
}

// Signed immediate: -128 to 127
int getSignedImmediate(uint16_t ir)
{
    int value = ir & 0xFF;

    if (value >= 128)
        value -= 256;

    return value;
}

// ==========================================
// 16-BIT ARITHMETIC
// ==========================================

// Wrap an integer into the signed 16-bit range.
int16_t wrap16(int32_t value)
{
    uint16_t bits = static_cast<uint16_t>(value);

    if (bits <= 32767)
        return static_cast<int16_t>(bits);

    return static_cast<int16_t>(
        static_cast<int32_t>(bits) - 65536
    );
}

// ==========================================
// CONDITION CODES
// ==========================================

void updateCC(int32_t val)
{
    cpu.cc[N] = val < 0;
    cpu.cc[Z] = val == 0;
    cpu.cc[P] = val > 0;
}

// ==========================================
// MEMORY
// ==========================================

void fetch()
{
    ram.mar = cpu.pc;

    cpu.ir = static_cast<uint16_t>(
        ram.mem[ram.mar]
    );

    cpu.pc++;
}

int16_t load(uint16_t address)
{
    ram.mar = address;
    ram.mdr = ram.mem[ram.mar];

    return ram.mdr;
}

void store(uint16_t address, int16_t value)
{
    ram.mar = address;
    ram.mdr = value;

    ram.mem[ram.mar] = ram.mdr;
}

// ==========================================
// STACK
// ==========================================

void push(int16_t value)
{
    if (cpu.sp < STACK_BASE)
        throw std::runtime_error("Stack overflow");

    ram.mem[cpu.sp] = value;
    cpu.sp--;
}

int16_t pop()
{
    if (cpu.sp == STACK_TOP)
        throw std::runtime_error("Stack underflow");

    cpu.sp++;
    return ram.mem[cpu.sp];
}

// ==========================================
// EXECUTION
// ==========================================

void execute()
{
    int op = getOpcode(cpu.ir);

    int dst = getReg(cpu.ir);
    int src = getReg2(cpu.ir);

    int immediate = getSignedImmediate(cpu.ir);
    uint8_t unsignedImmediate = getImmediate(cpu.ir);

    switch (op)
    {
    case NOP:
        break;

    case HLT:
        cpu.running = false;
        break;

    // --------------------------------------
    // DATA MOVEMENT
    // --------------------------------------

    case MOV:
        cpu.r[dst] = cpu.r[src];
        break;

    case MOVI:
        cpu.r[dst] = static_cast<int16_t>(immediate);
        break;

    // --------------------------------------
    // ARITHMETIC
    // --------------------------------------

    case ADD:
    {
        int32_t result = cpu.r[dst] + cpu.r[src];

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case ADDI:
    {
        int32_t result = cpu.r[dst] + immediate;

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case SUB:
    {
        int32_t result = cpu.r[dst] - cpu.r[src];

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case SUBI:
    {
        int32_t result = cpu.r[dst] - immediate;

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case MULTI:
    {
        int32_t result = cpu.r[dst] * immediate;

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    // --------------------------------------
    // BITWISE
    // --------------------------------------

    case AND:
    {
        uint16_t result =
            static_cast<uint16_t>(cpu.r[dst])
            & unsignedImmediate;

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case OR:
    {
        uint16_t result =
            static_cast<uint16_t>(cpu.r[dst])
            | unsignedImmediate;

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case XOR:
    {
        uint16_t result =
            static_cast<uint16_t>(cpu.r[dst])
            ^ unsignedImmediate;

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    case NOT:
    {
        uint16_t result =
            ~static_cast<uint16_t>(cpu.r[dst]);

        cpu.r[dst] = wrap16(result);
        updateCC(cpu.r[dst]);
        break;
    }

    // --------------------------------------
    // COMPARISON
    // --------------------------------------

    case CMP:
    {
        int32_t result =
            static_cast<int32_t>(cpu.r[dst])
            - static_cast<int32_t>(cpu.r[src]);

        updateCC(result);
        break;
    }

    case CMPI:
    {
        int32_t result =
            static_cast<int32_t>(cpu.r[dst])
            - immediate;

        updateCC(result);
        break;
    }

    // --------------------------------------
    // MEMORY
    // --------------------------------------

    case LOAD:
        cpu.r[dst] = load(unsignedImmediate);
        break;

    case STORE:
        store(unsignedImmediate, cpu.r[dst]);
        break;

    // --------------------------------------
    // JUMPS
    // --------------------------------------

    case JMP:
        cpu.pc = unsignedImmediate;
        break;

    case JZ:
        if (cpu.cc[Z])
            cpu.pc = unsignedImmediate;
        break;

    case JNZ:
        if (!cpu.cc[Z])
            cpu.pc = unsignedImmediate;
        break;

    case JG:
        if (cpu.cc[P])
            cpu.pc = unsignedImmediate;
        break;

    case JL:
        if (cpu.cc[N])
            cpu.pc = unsignedImmediate;
        break;

    // --------------------------------------
    // STACK
    // --------------------------------------

    case PUSH:
        push(cpu.r[dst]);
        break;

    case POP:
        cpu.r[dst] = pop();
        break;

    // --------------------------------------
    // SUBROUTINES
    // --------------------------------------

    case CALL:
        push(static_cast<int16_t>(cpu.pc));
        cpu.pc = unsignedImmediate;
        break;

    case RET:
        cpu.pc = static_cast<uint16_t>(pop());
        break;

    // --------------------------------------
    // INVALID INSTRUCTION
    // --------------------------------------

    default:
        throw std::runtime_error(
            "Invalid opcode: " + std::to_string(op)
        );
    }
}

// ==========================================
// PROGRAM LOADING
// ==========================================

void loadProgram(const std::vector<uint16_t>& program)
{
    if (program.size() > STACK_BASE)
        throw std::runtime_error("Program overlaps stack");

    ram = RAM{};
    cpu = CPU{};

    for (size_t i = 0; i < program.size(); i++)
    {
        ram.mem[i] = static_cast<int16_t>(program[i]);
    }
}

// ==========================================
// FETCH-DECODE-EXECUTE LOOP
// ==========================================

void run(uint64_t maxInstructions = 1000000)
{
    cpu.running = true;

    uint64_t instructionsExecuted = 0;

    while (cpu.running)
    {
        if (instructionsExecuted >= maxInstructions)
        {
            throw std::runtime_error(
                "Maximum instruction count reached"
            );
        }

        fetch();
        execute();

        instructionsExecuted++;
    }
}

// ==========================================
// DEBUGGING
// ==========================================

void dumpCPU()
{
    std::cout << "\n========== CPU STATE ==========\n";

    for (int i = 0; i < 8; i++)
    {
        std::cout << "R" << i << ": "
                  << cpu.r[i] << '\n';
    }

    std::cout << "PC: " << cpu.pc << '\n';
    std::cout << "SP: " << cpu.sp << '\n';
    std::cout << "IR: 0x" << std::hex << cpu.ir
              << std::dec << '\n';

    std::cout << "N: " << cpu.cc[N] << '\n';
    std::cout << "Z: " << cpu.cc[Z] << '\n';
    std::cout << "P: " << cpu.cc[P] << '\n';

    std::cout << "Running: " << cpu.running << '\n';

    std::cout << "===============================\n";
}

int main()
{
    std::vector<uint16_t> program = {
        static_cast<uint16_t>((MOVI << 11) | (0 << 8) | 10),
        static_cast<uint16_t>((MOVI << 11) | (1 << 8) | 20),
        static_cast<uint16_t>((ADD << 11) | (0 << 8) | (1 << 5)),
        static_cast<uint16_t>((CMPI << 11) | (0 << 8) | 30),
        static_cast<uint16_t>(HLT << 11)
    };

    loadProgram(program);
    run();

    dumpCPU();

    return 0;
}