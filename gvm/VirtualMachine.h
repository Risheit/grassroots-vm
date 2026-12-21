#pragma once

#include "Constants.h"
#include "std/io.h"
#include "std/memory.h" // IWYU pragma: keep
#include <stdint.h>

static_assert(sizeof(double) == 8, "Size of double on machine must be 8 bytes");
static_assert(sizeof(float) == 4, "Size of float on machine must be 4 bytes");

typedef struct Machine Machine;

typedef struct {
  MemOffset linkTable;   // lt_off
  MemOffset codeSection; // code_off
  MemOffset codeSectionEnd; // Kept in GVM to make bounds checks easier.
  MemOffset typeTable;   // type_off
  MemOffset dataSection; // data_off
} GBCOffsets;

// Runs the virtual machine over a given gbcFile. This returns a non-zero
// value on failure.
void runVirtualMachine(std_file *gbcFile);

#ifdef TEST_BUILD

// Returns a pointer to the program counter register for read/write access.
[[nodiscard]]
MemOffset *getProgramCounter(Machine *machine);

// Returns a reference to a register in the machine.
[[nodiscard]]
Register *getRegister(Machine *machine, uint32_t index);

// Returns a reference to the stack offset.
[[nodiscard]]
uint32_t *getStackOffset(Machine *machine);

// Returns a reference to the exit status of the machine (true if it should exit).
[[nodiscard]]
bool *getExitState(Machine *machine);

// Reads and consumes a GBC file header from the start of [gbcFile]. Returns
// the section offsets read. If the header contains an invalid identifier or
// version number, this function exits with the program with an error.
GBCOffsets consumeSectionOffsets(std_arena *arena, std_file *gbcFile);

// Reads and consumes the GBC file identifier at the start of [gbcFile].
// Exits unless identifier is correct. Returns the identifier read.
void consumeIdentifier(std_arena *restrict arena, std_file *restrict gbcFile);

// Reads and consumes the GBC version number at the start of [gbcFile].
// Exits unless the version number is correct.
// Returns an array of length four allocated into [arena].
void consumeVersionNumber(std_arena *restrict arena,
                          std_file *restrict gbcFile);

// Reads up to GBC_MAX_PAGE_SZ instructions from the code page 
// at index [absPageIndex] in the code section.
void readCodePage(Machine *machine, PageIndex absPageIndex);

// Creates a new virtual machine instance.
[[nodiscard]]
Machine *initVirtualMachine(std_file *gbcFile);

// Destroys an existing virtual machine instance.
void destroyVirtualMachine(Machine *machine);

// Reads the next instruction at the current program counter and advances it.
Instr consumeNextInstruction(Machine *machine);

// Runs an instruction on the given virtual machine instance.
void runInstruction(Machine *machine, Instr instr);

#endif
