#include "VirtualMachine.h"
#include "Constants.h"
#include "std/error.h"
#include "std/io.h"
#include "std/memory.h"
#include <assert.h>
#include <stdint.h>

// Holds required details to run the VM
struct Machine {
  // GBC data
  GBCOffsets sections;

  // Underlying data
  std_arena *buffer; // Machine's storage buffer
  std_file *file;    // Open GBC file

  // Specialized Registers
  Register *rPc; // Program counter
  Register *rIf; // Comp results
  Register *rEc; // Exit code

  // Memory
  Register registers[GBC_MAX_REGS];
  Register stack[GVM_STACK_MAX_REGS];
  uint32_t stackOffset;

  // Code handling
  PageIndex
      codePageIndex[GBC_MAX_CONCURRENT_PAGES]; // Absolute page index
                                               // inside GBC file (-1 for N/A)
  Instr codePages[GBC_MAX_CONCURRENT_PAGES][GBC_MAX_PAGE_INSTRS];
  uint16_t freePage; // Next page in 0-index that is available to be written to.
                     // If this is >= GBC_MAX_PAGE_SZ, then it wraps to 0.

  // TODO: Static data

  bool shouldExit; // Has program ended?
};

#define printGVMError(fmt, ...)                                                \
  std_eprintf((fmt)__VA_OPT__(, ) __VA_ARGS__);                                \
  std_eprintf(" in %s at location %p\n",                                       \
              std_buf(std_file_name(machine->file)),                           \
              (void *)machine->rPc->valu)

#define exitBadInstruction(fmt, ...)                                           \
  printGVMError((fmt)__VA_OPT__(, ) __VA_ARGS__);                              \
  std_exit(EXIT_BAD_INSTR)

#define exitMemError(fmt, ...)                                                 \
  printGVMError((fmt)__VA_OPT__(, ) __VA_ARGS__);                              \
  std_exit(EXIT_MEM_ERR)

[[nodiscard]] static inline uint32_t instrOpcode(Instr instr) {
  return instr & GBC_OPCODE_MASK;
}

[[nodiscard]] static inline uint32_t instrFunc(Instr instr) {
  return (instr & GBC_FUNC_MASK) >> GBC_FUNC_SHIFT;
}
[[nodiscard]] static inline Register *instrT1RegA(Machine *machine,
                                                  Instr instr) {
  const uint32_t index = (instr & GBC_T1_REG_A_MASK) >> GBC_T1_REG_A_SHIFT;

  if (index > GBC_MAX_REGS) {
    exitBadInstruction("Accessing invalid register %u", index);
  }

  return &machine->registers[index];
}

[[nodiscard]] static inline uint32_t instrT1Imm(Instr instr) {
  return (instr & GBC_T1_IMM_MASK) >> GBC_T1_IMM_SHIFT;
}

[[nodiscard]] static inline Register *instrT2RegA(Machine *machine,
                                                  Instr instr) {
  const uint32_t index = (instr & GBC_T2_REG_A_MASK) >> GBC_T2_REG_A_SHIFT;

  if (index > GBC_MAX_REGS) {
    exitBadInstruction("Accessing invalid register %u", index);
  }

  return &machine->registers[index];
}

[[nodiscard]] static inline Register *instrT2RegB(Machine *machine,
                                                  Instr instr) {
  const uint32_t index = (instr & GBC_T2_REG_B_MASK) >> GBC_T2_REG_B_SHIFT;

  if (index > GBC_MAX_REGS) {
    exitBadInstruction("Accessing invalid register %u", index);
  }

  return &machine->registers[index];
}

[[nodiscard]] static inline uint32_t instrT2Imm(Instr instr) {
  return (instr & GBC_T2_IMM_MASK) >> GBC_T2_IMM_SHIFT;
}

[[nodiscard]] static inline Register *instrT3RegA(Machine *machine,
                                                  Instr instr) {
  const uint32_t index = (instr & GBC_T3_REG_A_MASK) >> GBC_T3_REG_A_SHIFT;

  if (index > GBC_MAX_REGS) {
    exitBadInstruction("Accessing invalid register %u", index);
  }

  return &machine->registers[index];
}

[[nodiscard]] static inline Register *instrT3RegB(Machine *machine,
                                                  Instr instr) {
  const uint32_t index = (instr & GBC_T3_REG_B_MASK) >> GBC_T3_REG_B_SHIFT;

  if (index > GBC_MAX_REGS) {
    exitBadInstruction("Accessing invalid register %u", index);
  }

  return &machine->registers[index];
}

[[nodiscard]] static inline Register *instrT3RegC(Machine *machine,
                                                  Instr instr) {
  const uint32_t index = (instr & GBC_T3_REG_C_MASK) >> GBC_T3_REG_C_SHIFT;

  if (index > GBC_MAX_REGS) {
    exitBadInstruction("Accessing invalid register %u", index);
  }

  return &machine->registers[index];
}

// Reads the file, exiting with an error if there is a read error or if the end
// of file is read.
[[nodiscard]]
static inline void *readFileChecked(std_file *file, std_arena *arena, size_t n,
                                    size_t size) {
  std_szptr read = std_file_read(file, arena, n, size);

  // Assert validity of read bytes
  if (read.size < n * size) {
    if (std_file_err(file) != FERR_EOF) {
      std_errno_msg("File read error");
    } else {
      std_errno_msg("Unexpected file end");
    }
    std_exit(EXIT_FILE_ERR);
  }

  return read.raw;
}

TEST_STATIC void consumeIdentifier(std_arena *arena, std_file *gbcFile) {
  uint64_t *ident = readFileChecked(gbcFile, arena, 1, sizeof(uint64_t));
  if (*ident != GBC_IDENT) {
    std_eprintf("File is not a GBC file!\n");
    std_exit(EXIT_FILE_ERR);
  }
}

TEST_STATIC void consumeVersionNumber(std_arena *arena, std_file *gbcFile) {
  uint16_t *version =
      readFileChecked(gbcFile, arena, GBC_VER_BYTES, sizeof(uint16_t));

  bool isIncorrectVersion =
      version[0] != GBC_VER_MAJOR || version[1] != GBC_VER_MINOR;
  if (isIncorrectVersion) {
    std_eprintf(
        "GBC file is incorrect version: is v%d.%d.%d, needs v%d.0 - v%d.%d!\n",
        version[0], version[1], version[2], GBC_VER_MAJOR, GBC_VER_MAJOR,
        GBC_VER_MINOR);
    std_exit(EXIT_FILE_ERR);
  }
}

TEST_STATIC GBCOffsets consumeSectionOffsets(std_arena *arena,
                                             std_file *gbcFile) {
  const MemOffset *readOffsets =
      readFileChecked(gbcFile, arena, 4, sizeof(MemOffset));
  GBCOffsets offsets = {
      .linkTable = readOffsets[0],
      .codeSection = readOffsets[1],
      .typeTable = readOffsets[2],
      .dataSection = readOffsets[3],
  };

  // link table < code section < type table < data section
  // Everything except code section is optional (is 0).
  if (offsets.codeSection == 0 ||
      (offsets.linkTable > 0 && offsets.linkTable >= offsets.codeSection) ||
      (offsets.typeTable > 0 && offsets.codeSection >= offsets.typeTable) ||
      (offsets.dataSection > 0 && offsets.codeSection >= offsets.dataSection) ||
      (offsets.dataSection > 0 && offsets.typeTable >= offsets.dataSection)) {
    std_eprintf("Invalid GBC Headers.\n");
    std_exit(EXIT_FILE_ERR);
  }

  offsets.codeSectionEnd =
      0xFFFFFFFFFFFFFFFF; // No upper bound to code section.
  if (offsets.typeTable > 0) {
    offsets.codeSectionEnd = offsets.typeTable;
  } else if (offsets.dataSection > 0) {
    offsets.codeSectionEnd = offsets.dataSection;
  }

  return offsets;
}

static GBCOffsets parseHeader(std_file *gbcFile) {
  std_file_seek(gbcFile, 0, FSEEK_SET);

  GBCOffsets offsets = {};
  std_with_arena(arena, std_dyn_arena()) {
    consumeIdentifier(arena, gbcFile);
    consumeVersionNumber(arena, gbcFile);
    offsets = consumeSectionOffsets(arena, gbcFile);
  }

  return offsets;
}

// Clears any data after an end marker read (0x0000 0000) to prevent
// data from being read as code.
static void trimExcessRead(Instr codePage[GBC_MAX_PAGE_INSTRS]) {
  uint32_t codeEnd = 0; // 0x0000 0000

  for (size_t i = 0; i < GBC_MAX_PAGE_INSTRS; i++) {
    if (codePage[i] == codeEnd) {
      size_t remainingBuffer = GBC_MAX_PAGE_SZ - (i * sizeof(Instr));
      // Keep end marker in code page
      std_memset(codePage + i + 1, 0xDD, remainingBuffer);
      return;
    }
  }
}

TEST_STATIC void readCodePage(Machine *machine, PageIndex absPageIndex) {
  // Steps:
  //  - Calculate starting offset of the code page in that file.
  //  - Read GBC_MAX_PAGE_SZ bytes from that offset or until 0x0000 0000 is
  //  read.
  //  - Increase freePage by 1 or reset it to 0 (if > GBC_MAX_CONCURRENT_PAGES).

  std_assert(absPageIndex >= 0, "invalid code page read at %llu",
             machine->rPc->valu);

  MemOffset pageOffsetInFile = (GBC_MAX_PAGE_SZ * (MemOffset)absPageIndex) +
                               machine->sections.codeSection;

  // Read page from file
  std_file_seek(machine->file, pageOffsetInFile, FSEEK_SET);
  size_t read =
      std_file_readp(machine->file, machine->codePages[machine->freePage],
                     GBC_MAX_PAGE_INSTRS, sizeof(Instr));

  if (read < GBC_MAX_PAGE_INSTRS && std_file_err(machine->file) != FERR_EOF) {
    std_eprintf("Failed to read GBC file %s!\n",
                std_buf(std_file_name(machine->file)));
    std_exit(EXIT_FILE_ERR);
  } else if (std_file_err(machine->file) == FERR_EOF) { // Ignore EOF
    std_file_reset_err(machine->file);
  }

  trimExcessRead(machine->codePages[machine->freePage]);

  machine->codePageIndex[machine->freePage] = absPageIndex;

  // Increment free page or reset to 0
  machine->freePage++;
  if (machine->freePage >= GBC_MAX_CONCURRENT_PAGES) {
    machine->freePage = 0;
  }
}

TEST_STATIC Machine *initVirtualMachine(std_file *gbcFile) {
  std_arena *buffer = std_dyn_arena();
  Machine *machine = std_arena_alloc(buffer, sizeof(Machine));

  machine->buffer = buffer;
  machine->file = gbcFile;
  machine->shouldExit = false;

  std_memset(machine->codePages, 0, GBC_MAX_CONCURRENT_PAGES * GBC_MAX_PAGE_SZ);
  machine->freePage = 0;
  std_memset(machine->codePageIndex, -1,
             GBC_MAX_CONCURRENT_PAGES * sizeof(PageIndex));

  machine->sections = parseHeader(gbcFile);
  machine->rPc = &machine->registers[GBC_REG_PC];
  machine->rIf = &machine->registers[GBC_REG_IF];
  machine->rEc = &machine->registers[GBC_REG_EC];

  // Set all registers to 0 as unsigned int (type 0)
  std_memset(machine->registers, 0, GBC_MAX_REGS * sizeof(Register));

  // Initialize empty stack
  std_memset(machine->stack, 0, GVM_STACK_SIZE);
  machine->stackOffset = 0;

  // Initialize program counter to start of file
  machine->rPc->valu = machine->sections.codeSection;
  if (machine->rPc->valu == 0) {
    std_eprintf("Invalid initial code offset %llu", machine->rPc->valu);
    std_exit(EXIT_FILE_ERR);
  }

  readCodePage(machine, 0); // Load first code page into memory

  return machine;
}

TEST_STATIC void destroyVirtualMachine(Machine *machine) {
  std_arena_destroy(machine->buffer);
}

// Get the currently loaded code page located in the index [absPageIndex]
// within the loaded GBC file code section.
static Instr *getLoadedCodePage(Machine *machine, PageIndex absPageIndex) {
  for (PageIndex i = 0; i < GBC_MAX_CONCURRENT_PAGES; i++) {
    if (machine->codePageIndex[i] == absPageIndex) {
      return machine->codePages[i];
    }
  }

  return nullptr;
}

TEST_STATIC Instr consumeNextInstruction(Machine *machine) {
  // Convert from memory address to index in codePage array.
  //  RelOffset = rPc - sections.codeSection (rpc >= codeSection)
  //  PageIndex = floor(RelOffset / PG_SIZE)
  //    Which absolute code page index? We then linear search through
  //    current code pages loaded in to find the correct one.
  //  MemIndex = (RelOffset % PG_SIZE) / sizeof(Instr)

  MemOffset pc = machine->rPc->valu;

  if (pc < machine->sections.codeSection ||
      pc >= machine->sections.codeSectionEnd) {
    std_eprintf("Program counter out of program code bounds at %p.\n",
                (void *)pc);
    std_exit(EXIT_MEM_ERR);
  }

  const MemOffset relOffset = pc - machine->sections.codeSection;
  const PageIndex absPageIndex = (PageIndex)(relOffset / GBC_MAX_PAGE_SZ);

  Instr *page = getLoadedCodePage(machine, absPageIndex);
  if (!page) { // Page not loaded in memory
    readCodePage(machine, absPageIndex);
    page = getLoadedCodePage(machine, absPageIndex);
    std_assert(page != nullptr, "pc out of section bounds at %llu",
               machine->rPc->valu);
  }

  machine->rPc->valu += sizeof(Instr);

  const MemOffset inPageOffset = (relOffset % GBC_MAX_PAGE_SZ) / sizeof(Instr);
  return page[inPageOffset];
}

TEST_HELPER MemOffset *getProgramCounter(Machine *machine) {
  return &machine->rPc->valu;
}

TEST_HELPER Register *getRegister(Machine *machine, uint32_t index) {
  return &machine->registers[index];
}

TEST_HELPER uint32_t *getStackOffset(Machine *machine) {
  return &machine->stackOffset;
}

TEST_HELPER bool *getExitState(Machine *machine) {
  return &machine->shouldExit;
}

static void pushRegisterToStack(Machine *machine, const Register *reg) {
  if (machine->stackOffset >= GVM_STACK_MAX_REGS) {
    exitMemError("Stack overflow when pushing to stack");
  }

  machine->stack[machine->stackOffset] = *reg;
  machine->stackOffset++;
}

static void popRegisterFromStack(Machine *machine, Register *out) {
  if (machine->stackOffset <= 0) {
    exitMemError("Stack underflow when popping from stack");
  }

  machine->stackOffset--;
  *out = machine->stack[machine->stackOffset];
}

TEST_STATIC void runInstruction(Machine *machine, Instr instr) {
  // Small shared memory scratch arena
  static std_arena *scratch = nullptr;
  if (scratch == nullptr) {
    scratch = std_arena_create(3 * sizeof(uint64_t), ARENA_STOP_RESIZE);
  } else {
    std_arena_clean(scratch);
  }

  switch (instrOpcode(instr)) {
  case GBC_OP_LOADR: {
    Register *regDest = instrT2RegA(machine, instr);
    const Register *regSource = instrT2RegB(machine, instr);
    const uint16_t immediate =
        instrT2Imm(instr) & 0x0007; // Only consider bottom 3 bits

    const uint16_t readAmt = immediate == 0 ? 8 : immediate;
    std_file_seek(machine->file, regSource->valu, FSEEK_SET);

    regDest->valu = 0;
    regDest->type = RT_uint;
    std_file_readp(machine->file, &regDest->valu, readAmt, sizeof(byte));

    break;
  }

  case GBC_OP_LOAD: {
    // TODO
    break;
  }

  case GBC_OP_JUMP: {
    const uint32_t func = instrFunc(instr);
    const uint32_t imm = instrT1Imm(instr);
    switch (func) {
    case 0:
      machine->rPc->valu += imm;
      break;
    case 1:
      machine->rPc->valu -= imm;
      break;
    case 2:
      if (machine->rIf->valu > 0)
        machine->rPc->valu += imm;
      break;
    case 3:
      if (machine->rIf->valu > 0)
        machine->rPc->valu -= imm;
      break;
    default: // Should never occur
      std_panic("Impossible JUMP func value %u", func);
    }
    break;
  }

  case GBC_OP_JMPR: {
    const uint32_t func = instrFunc(instr);
    const Register *regA = instrT1RegA(machine, instr);

    switch (func) {
    case 0:
      machine->rPc->valu = regA->valu;
      break;
    case 1:
      if (machine->rIf->valu > 0)
        machine->rPc->valu = regA->valu;
      break;
    default:
      exitBadInstruction("Invalid JMPR func value %u", func);
    }

    break;
  }

  case GBC_OP_ADD: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    switch (regB->type) {
    case RT_uint:
      regA->type = RT_uint;
      regA->valu = regB->valu + regC->valu;
      break;
    case RT_int:
      regA->type = RT_int;
      regA->vali = regB->vali + regC->vali;
      break;
    case RT_float:
      regA->type = RT_float;
      regA->valf = regB->valf + regC->valf;
      break;
    }

    break;
  }

  case GBC_OP_SUB: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    switch (regB->type) {
    case RT_uint:
      regA->type = RT_uint;
      regA->valu = regB->valu - regC->valu;
      break;
    case RT_int:
      regA->type = RT_int;
      regA->vali = regB->vali - regC->vali;
      break;
    case RT_float:
      regA->type = RT_float;
      regA->valf = regB->valf - regC->valf;
      break;
    }

    break;
  }

  case GBC_OP_MUL: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    switch (regB->type) {
    case RT_uint:
      regA->type = RT_uint;
      regA->valu = regB->valu * regC->valu;
      break;
    case RT_int:
      regA->type = RT_int;
      regA->vali = regB->vali * regC->vali;
      break;
    case RT_float:
      regA->type = RT_float;
      regA->valf = regB->valf * regC->valf;
      break;
    }

    break;
  }

  case GBC_OP_DIV: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    switch (regB->type) {
    case RT_uint:
      regA->type = RT_uint;
      regA->valu = regB->valu / regC->valu;
      break;
    case RT_int:
      regA->type = RT_int;
      regA->vali = regB->vali / regC->vali;
      break;
    case RT_float:
      regA->type = RT_float;
      regA->valf = regB->valf / regC->valf;
      break;
    }

    break;
  }

  case GBC_OP_MOD: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    switch (regB->type) {
    case RT_uint:
      regA->type = RT_uint;
      regA->valu = regB->valu % regC->valu;
      break;
    case RT_int:
      regA->type = RT_int;
      regA->vali = regB->vali % regC->vali;
      break;
    case RT_float:
      exitBadInstruction("Invalid attempt to run MOD on float registers");
      break;
    }

    break;
  }

  case GBC_OP_NOT: {
    Register *regA = instrT2RegA(machine, instr);
    const Register *regB = instrT2RegB(machine, instr);

    regA->valu = ~regB->valu;
    regA->type = regB->type;
    break;
  }

  case GBC_OP_AND: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    regA->valu = regB->valu & regC->valu;
    regA->type = regB->type;
    break;
  }

  case GBC_OP_OR: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    regA->valu = regB->valu | regC->valu;
    regA->type = regB->type;
    break;
  }

  case GBC_OP_XOR: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    regA->valu = regB->valu ^ regC->valu;
    regA->type = regB->type;
    break;
  }

  case GBC_OP_SHFTI: {
    Register *regA = instrT2RegA(machine, instr);
    const uint32_t func = instrFunc(instr);
    const Register *regB = instrT2RegB(machine, instr);
    const uint32_t imm = instrT2Imm(instr);

    switch (func) {
    case 0:
      switch (regB->type) {
      case RT_uint:
        regA->type = RT_uint;
        regA->valu = regB->valu << imm;
        break;
      case RT_int:
        regA->type = RT_int;
        regA->vali = regB->vali << imm;
        break;
      case RT_float:
        exitBadInstruction("Invalid attempt to run SHFTI on float registers");
        break;
      }

      break;
    case 1:
      switch (regB->type) {
      case RT_uint:
        regA->type = RT_uint;
        regA->valu = regB->valu >> imm;
        break;
      case RT_int:
        regA->type = RT_int;
        regA->vali = regB->vali >> imm;
        break;
      case RT_float:
        exitBadInstruction("Invalid attempt to run SHFTI on float registers");
        break;
      }

      break;
    default:
      exitBadInstruction("Invalid SHFTI func value %u", func);
    }

    break;
  }

  case GBC_OP_SHFT: {
    const uint32_t func = instrFunc(instr);
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const Register *regC = instrT3RegC(machine, instr);

    switch (func) {
    case 0:
      switch (regB->type) {
      case RT_uint:
        regA->type = RT_uint;
        regA->valu = regB->valu << regC->valu;
        break;
      case RT_int:
        regA->type = RT_int;
        regA->vali = regB->vali << regC->valu;
        break;
      case RT_float:
        exitBadInstruction("Invalid attempt to run SHFT on float registers");
        break;
      }

      break;
    case 1:
      switch (regB->type) {
      case RT_uint:
        regA->type = RT_uint;
        regA->valu = regB->valu >> regC->valu;
        break;
      case RT_int:
        regA->type = RT_int;
        regA->vali = regB->vali >> regC->valu;
        break;
      case RT_float:
        exitBadInstruction("Invalid attempt to run SHFT on float registers");
        break;
      }

      break;
    default:
      exitBadInstruction("Invalid SHFT func value %u", func);
    }

    break;
  }

  case GBC_OP_LT: {
    const Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);

    switch (regA->type) {
    case RT_uint:
      machine->rIf->valu = (uint64_t)(regA->valu < regB->valu);
      break;
    case RT_int:
      machine->rIf->valu = (uint64_t)(regA->vali < regB->vali);
      break;
    case RT_float:
      machine->rIf->valu = (uint64_t)(regA->valf < regB->valf);
      break;
    }

    break;
  }

  case GBC_OP_LE: {
    const Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);

    switch (regA->type) {
    case RT_uint:
      machine->rIf->valu = (uint64_t)(regA->valu <= regB->valu);
      break;
    case RT_int:
      machine->rIf->valu = (uint64_t)(regA->vali <= regB->vali);
      break;
    case RT_float:
      machine->rIf->valu = (uint64_t)(regA->valf <= regB->valf);
      break;
    }

    break;
  }

  case GBC_OP_EQ: {
    const Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);

    switch (regA->type) {
    case RT_uint:
      machine->rIf->valu = (uint64_t)(regA->valu == regB->valu);
      break;
    case RT_int:
      machine->rIf->valu = (uint64_t)(regA->vali == regB->vali);
      break;
    case RT_float:
      machine->rIf->valu = (uint64_t)(regA->valf == regB->valf);
      break;
    }

    break;
  }

  case GBC_OP_PUSH: {
    const Register *regA = instrT1RegA(machine, instr);
    pushRegisterToStack(machine, regA);
    break;
  }

  case GBC_OP_POP: {
    Register *regA = instrT1RegA(machine, instr);
    popRegisterFromStack(machine, regA);
    break;
  }

  case GBC_OP_CALL: {
    // TODO
    break;
  }

  case GBC_OP_MOVE: {
    Register *regA = instrT2RegA(machine, instr);
    const Register *regB = instrT2RegB(machine, instr);
    *regA = *regB;
    break;
  }

  case GBC_OP_MOVEI: {
    Register *regA = instrT1RegA(machine, instr);
    const uint32_t func = instrFunc(instr);
    const uint32_t imm = instrT1Imm(instr);

    std_assert(func <= 3, "Invalid func format");
    std_assert(imm <= UINT16_MAX, "Invalid immediate");

    regA->valu |= (uint64_t)imm << 16 * func;
    break;
  }

  case GBC_OP_TYPE: {
    Register *regA = instrT3RegA(machine, instr);
    const Register *regB = instrT3RegB(machine, instr);
    const uint32_t func = instrFunc(instr);

    regA->valu = regB->valu;
    switch (func) {
    case 0:
      regA->type = RT_uint;
      break;
    case 1:
      regA->type = RT_int;
      break;
    case 2:
      regA->type = RT_float;
      break;
    case 3:
      exitBadInstruction(
          "Attempted to set invalid register type running TYPE with func %d",
          func);
      break;
    }

    break;
  }

  case GBC_OP_EXIT: {
    machine->shouldExit = true;
    break;
  }

  default: {
    if (instr == 0) { // End marker
      machine->shouldExit = true;
    } else {
      exitBadInstruction("Invalid GBC Opcode 0x%x for instruction 0x%x",
                         instrOpcode(instr), instr);
    }

    break;
  }
  }

  // Cleanup: Ensure machine state is valid after an instruction is run

  // Set any constant register values
  machine->registers[GBC_REG_ZERO].valu = 0;

  // Set any constant register types
  machine->registers[GBC_REG_ZERO].type = RT_uint;
  machine->registers[GBC_REG_PC].type = RT_uint;
  machine->registers[GBC_REG_IF].type = RT_uint;
  machine->registers[GBC_REG_EC].type = RT_int;
}

void runVirtualMachine(std_file *gbcFile) {
  Machine *machine = initVirtualMachine(gbcFile);

  // TODO
  // 1. Read next page into memory based on PC.
  //  1a. Overwrite oldest memory if necessary.
  // 2. Run instruction at current PC.
  //  2a. Switch based on op.
  // 3. Increment counter.

  while (!machine->shouldExit) {
    Instr instr = consumeNextInstruction(machine);
    runInstruction(machine, instr);
  }

  destroyVirtualMachine(machine);
}
