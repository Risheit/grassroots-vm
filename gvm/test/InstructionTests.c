#include "Constants.h"
#include "VirtualMachine.h"
#include "std/memory.h"
#include "std/testing.h"
#include <stdint.h>

static void setUint(Register *reg, uint64_t val) {
  reg->type = RT_uint;
  reg->valu = val;
}

static void setInt(Register *reg, int64_t val) {
  reg->type = RT_int;
  reg->vali = val;
}

static void setFlt(Register *reg, double val) {
  reg->type = RT_float;
  reg->valf = val;
}

TEST(runLOADR, Machine *machine) {
  const Instr loadrImm0 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 0);
  const Instr loadrImm1 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 1);
  const Instr loadrImm2 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 2);
  const Instr loadrImm3 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 3);
  const Instr loadrImm4 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 4);
  const Instr loadrImm5 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 5);
  const Instr loadrImm6 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 6);
  const Instr loadrImm7 = GBC_createT2Instr(GBC_OP_LOADR, 0, 1, 2, 7);
  const MemOffset uint8Address = 0xAE;

  Register *regDest = getRegister(machine, 1);
  Register *regSource = getRegister(machine, 2);

  // Manually set source register to point to address of uint8 in file
  setUint(regSource, uint8Address);

  runInstruction(machine, loadrImm0);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF1F2F3F4F5F6F7F8);

  // endian-conversion means that lowest-order bytes are read first

  runInstruction(machine, loadrImm1);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF8);

  runInstruction(machine, loadrImm2);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF7F8);

  runInstruction(machine, loadrImm3);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF6F7F8);

  runInstruction(machine, loadrImm4);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF5F6F7F8);

  runInstruction(machine, loadrImm5);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF4F5F6F7F8);

  runInstruction(machine, loadrImm6);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF3F4F5F6F7F8);

  runInstruction(machine, loadrImm7);
  IS_TRUE(regDest->type == RT_uint);
  IS_TRUE(regDest->valu == 0xF2F3F4F5F6F7F8);
}

TEST(runJUMP, Machine *machine) {
  static const uint16_t jumpAmt = 0xABAB;
  static const MemOffset initPcValue = 0xC0000000;
  static const Instr jumpUp = GBC_createT1Instr(GBC_OP_JUMP, 0, 0, jumpAmt);
  static const Instr jumpDown = GBC_createT1Instr(GBC_OP_JUMP, 1, 0, jumpAmt);
  static const Instr jumpUpIf = GBC_createT1Instr(GBC_OP_JUMP, 2, 0, jumpAmt);
  static const Instr jumpDownIf = GBC_createT1Instr(GBC_OP_JUMP, 3, 0, jumpAmt);

  Register *rIf = getRegister(machine, GBC_REG_IF);
  MemOffset *rPc = getProgramCounter(machine);

  *rPc = initPcValue;
  runInstruction(machine, jumpUp);
  IS_TRUE(*rPc == initPcValue + jumpAmt);

  *rPc = initPcValue;
  runInstruction(machine, jumpDown);
  IS_TRUE(*rPc == initPcValue - jumpAmt);

  *rPc = initPcValue;
  rIf->valu = 0;
  runInstruction(machine, jumpUpIf);
  IS_TRUE(*rPc == initPcValue);

  *rPc = initPcValue;
  rIf->valu = 1;
  runInstruction(machine, jumpUpIf);
  IS_TRUE(*rPc == initPcValue + jumpAmt);

  *rPc = initPcValue;
  rIf->valu = 88;
  runInstruction(machine, jumpUpIf);
  IS_TRUE(*rPc == initPcValue + jumpAmt);

  *rPc = initPcValue;
  rIf->valu = 0;
  runInstruction(machine, jumpDownIf);
  IS_TRUE(*rPc == initPcValue);

  *rPc = initPcValue;
  rIf->valu = 1;
  runInstruction(machine, jumpDownIf);
  IS_TRUE(*rPc == initPcValue - jumpAmt);

  *rPc = initPcValue;
  rIf->valu = 88;
  runInstruction(machine, jumpDownIf);
  IS_TRUE(*rPc == initPcValue - jumpAmt);
}

TEST(runJMPR, Machine *machine) {
  static const MemOffset initPcValue = 0xC0000000;
  static const MemOffset jumpPcValue = 0xDEADBEEF;
  static const Instr jmpr = GBC_createT1Instr(GBC_OP_JMPR, 0, 1, 0);
  static const Instr jmprIf = GBC_createT1Instr(GBC_OP_JMPR, 1, 1, 0);

  getRegister(machine, 1)->valu = jumpPcValue;
  Register *rIf = getRegister(machine, GBC_REG_IF);
  MemOffset *rPc = getProgramCounter(machine);

  *rPc = initPcValue;
  runInstruction(machine, jmpr);
  IS_TRUE(*rPc == jumpPcValue);

  *rPc = initPcValue;
  rIf->valu = 0;
  runInstruction(machine, jmprIf);
  IS_TRUE(*rPc == initPcValue);

  *rPc = initPcValue;
  rIf->valu = 1;
  runInstruction(machine, jmprIf);
  IS_TRUE(*rPc == jumpPcValue);

  *rPc = initPcValue;
  rIf->valu = 88;
  runInstruction(machine, jmprIf);
  IS_TRUE(*rPc == jumpPcValue);
}

TEST(runADD, Machine *machine) {
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *regC = getRegister(machine, 3);

  // uint: 10 + 5 = 15
  setFlt(regA, 0.0); // Not Uint type to check type casting
  setUint(regB, 10);
  setUint(regC, 5);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_ADD, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == regB->valu + regC->valu);

  // int: 10 + (-3) = 7
  setUint(regA, 0);
  setInt(regB, 10);
  setInt(regC, -3);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_ADD, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == regB->vali + regC->vali);

  // float: 3.14 + (-0.14) = 3.0
  setUint(regA, 0);
  setFlt(regB, 3.14);
  setFlt(regC, -0.14);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_ADD, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_float);
  IS_TRUE(regA->valf == regB->valf + regC->valf);
}

TEST(runSUB, Machine *machine) {
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *regC = getRegister(machine, 3);

  // uint: 10 - 3 = 7
  setFlt(regA, 0.0);
  setUint(regB, 10);
  setUint(regC, 3);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_SUB, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == regB->valu - regC->valu);

  // int: 10 - (-3) = 13
  setUint(regA, 0);
  setInt(regB, 10);
  setInt(regC, -3);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_SUB, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == regB->vali - regC->vali);

  // float: 5.5 - 2.5 = 3.0
  setUint(regA, 0);
  setFlt(regB, 5.5);
  setFlt(regC, 2.5);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_SUB, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_float);
  IS_TRUE(regA->valf == regB->valf - regC->valf);
}

TEST(runMUL, Machine *machine) {
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *regC = getRegister(machine, 3);

  // uint: 6 * 7 = 42
  setFlt(regA, 0);
  setUint(regB, 6);
  setUint(regC, 7);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MUL, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == regB->valu * regC->valu);

  // int: (-6) * 7 = -42
  setUint(regA, 0);
  setInt(regB, -6);
  setInt(regC, 7);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MUL, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == regB->vali * regC->vali);

  // float: 2.5 * 4.0 = 10.0
  setUint(regA, 0);
  setFlt(regB, 2.5);
  setFlt(regC, 4.0);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MUL, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_float);
  IS_TRUE(regA->valf == regB->valf * regC->valf);
}

TEST(runDIV, Machine *machine) {
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *regC = getRegister(machine, 3);

  // uint: 15 / 4 = 3
  setFlt(regA, 0);
  setUint(regB, 15);
  setUint(regC, 4);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_DIV, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == regB->valu / regC->valu);

  // int: (-15) / 4 = -3
  setUint(regA, 0);
  setInt(regB, -15);
  setInt(regC, 4);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_DIV, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == regB->vali / regC->vali);

  // float: 7.5 / 2.5 = 3.0
  setUint(regA, 0);
  setFlt(regB, 7.5);
  setFlt(regC, 2.5);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_DIV, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_float);
  IS_TRUE(regA->valf == regB->valf / regC->valf);
}

TEST(runMOD, Machine *machine) {
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *regC = getRegister(machine, 3);

  // uint: 15 % 4 = 3
  setFlt(regA, 0);
  setUint(regB, 15);
  setUint(regC, 4);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MOD, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == regB->valu % regC->valu);

  // int: (-15) % 4 = -3
  setUint(regA, 0);
  setInt(regB, -15);
  setInt(regC, 4);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MOD, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == regB->vali % regC->vali);

  // float: MOD on float should fail
  setUint(regA, 0);
  setFlt(regB, 5.5);
  setFlt(regC, 2.0);

  IS_NONZERO_EXIT(
      runInstruction(machine, GBC_createT3Instr(GBC_OP_MOD, 0, 1, 2, 3)),
      EXIT_BAD_INSTR);
}

TEST(zeroRegNotModifiable, Machine *machine) {
  Register *regZero = getRegister(machine, GBC_REG_ZERO);
  Register *regB = getRegister(machine, 1);
  Register *regC = getRegister(machine, 2);

  setUint(regB, 10);
  setUint(regC, 5);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_ADD, 0, 0, 1, 2));
  IS_TRUE(regZero->valu == 0);
  IS_TRUE(regZero->type == RT_uint);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_SUB, 0, 0, 1, 2));
  IS_TRUE(regZero->valu == 0);
  IS_TRUE(regZero->type == RT_uint);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MUL, 0, 0, 1, 2));
  IS_TRUE(regZero->valu == 0);
  IS_TRUE(regZero->type == RT_uint);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_DIV, 0, 0, 1, 2));
  IS_TRUE(regZero->valu == 0);
  IS_TRUE(regZero->type == RT_uint);

  runInstruction(machine, GBC_createT3Instr(GBC_OP_MOD, 0, 0, 1, 2));
  IS_TRUE(regZero->valu == 0);
  IS_TRUE(regZero->type == RT_uint);
}

TEST(runSHFTI, Machine *machine) {
  const uint64_t initial = 0x9001000000000000;
  const uint64_t leftShiftExp = 0x8008000000000000;
  const uint64_t rightShiftUintExp = 0x1001000000000000;
  const int64_t rightShiftIntExp = 0xF001000000000000;

  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);

  setUint(regB, initial);

  // Check shifts on uint

  runInstruction(machine, GBC_createT2Instr(GBC_OP_SHFTI, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == leftShiftExp);
  IS_TRUE(regB->type == RT_uint);
  IS_TRUE(regB->valu = initial);

  runInstruction(
      machine, GBC_createT2Instr(GBC_OP_SHFTI, 1, 1, 1, 3)); // Run on 'A again
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == rightShiftUintExp);

  // Check shifts on int

  regB->type = RT_int;
  runInstruction(machine, GBC_createT2Instr(GBC_OP_SHFTI, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == (int64_t)leftShiftExp);
  IS_TRUE(regB->type == RT_int);
  IS_TRUE(regB->vali == (int64_t)initial);

  runInstruction(
      machine, GBC_createT2Instr(GBC_OP_SHFTI, 1, 1, 1, 3)); // Run on 'A again
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == rightShiftIntExp);

  // Check fail on float

  regB->type = RT_float;
  IS_NONZERO_EXIT(
      runInstruction(machine, GBC_createT2Instr(GBC_OP_SHFTI, 0, 1, 2, 3)),
      EXIT_BAD_INSTR);
}

TEST(runSHFT, Machine *machine) {
  const uint64_t initial = 0x9001000000000000;
  const uint64_t leftShiftExp = 0x8008000000000000;
  const uint64_t rightShiftUintExp = 0x1001000000000000;
  const int64_t rightShiftIntExp = 0xF001000000000000;

  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *regC = getRegister(machine, 3);

  setUint(regB, initial);
  setUint(regC, 3);

  // Check shifts on uint

  runInstruction(machine, GBC_createT3Instr(GBC_OP_SHFT, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == leftShiftExp);
  IS_TRUE(regB->type == RT_uint);
  IS_TRUE(regB->valu == initial);

  runInstruction(machine,
                 GBC_createT3Instr(GBC_OP_SHFT, 1, 1, 1, 3)); // Run on 'A again
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == rightShiftUintExp);

  // Check shifts on int

  regB->type = RT_int;
  runInstruction(machine, GBC_createT3Instr(GBC_OP_SHFT, 0, 1, 2, 3));
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == (int64_t)leftShiftExp);
  IS_TRUE(regB->type == RT_int);
  IS_TRUE(regB->vali == (int64_t)initial);

  runInstruction(machine,
                 GBC_createT3Instr(GBC_OP_SHFT, 1, 1, 1, 3)); // Run on 'A again
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == rightShiftIntExp);

  // Check fail on float

  regB->type = RT_float;
  IS_NONZERO_EXIT(
      runInstruction(machine, GBC_createT3Instr(GBC_OP_SHFT, 0, 1, 2, 3)),
      EXIT_BAD_INSTR);
}

TEST(runLT, Machine *machine) {
  const Instr ltInstr = GBC_createT3Instr(GBC_OP_LT, 0, 1, 2, 0);
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *rIf = getRegister(machine, GBC_REG_IF);

  rIf->valu = 0;
  setUint(regA, 5);
  setUint(regB, 10);
  runInstruction(machine, ltInstr);
  IS_TRUE(rIf->valu);

  setUint(regA, 200);
  runInstruction(machine, ltInstr);
  IS_FALSE(rIf->valu);

  rIf->valu = 0;
  setInt(regA, -10);
  setInt(regB, -5);
  runInstruction(machine, ltInstr);
  IS_TRUE(rIf->valu);

  setInt(regA, -3);
  runInstruction(machine, ltInstr);
  IS_FALSE(rIf->valu);

  rIf->valu = 0;
  setFlt(regA, 10.838);
  setFlt(regB, 199.2333);
  runInstruction(machine, ltInstr);
  IS_TRUE(rIf->valu);

  setFlt(regA, 299.9993);
  runInstruction(machine, ltInstr);
  IS_FALSE(rIf->valu);
}

TEST(runLE, Machine *machine) {
  const Instr leInstr = GBC_createT3Instr(GBC_OP_LE, 0, 1, 2, 0);
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *rIf = getRegister(machine, GBC_REG_IF);

  rIf->valu = 0;
  setUint(regA, 5);
  setUint(regB, 10);
  runInstruction(machine, leInstr);
  IS_TRUE(rIf->valu);

  rIf->valu = 0;
  setUint(regB, 5);
  runInstruction(machine, leInstr);
  IS_TRUE(rIf->valu);

  setUint(regA, 200);
  runInstruction(machine, leInstr);
  IS_FALSE(rIf->valu);

  rIf->valu = 0;
  setInt(regA, -10);
  setInt(regB, -5);
  runInstruction(machine, leInstr);
  IS_TRUE(rIf->valu);

  rIf->valu = 0;
  setInt(regB, -10);
  runInstruction(machine, leInstr);
  IS_TRUE(rIf->valu);

  setInt(regA, -3);
  runInstruction(machine, leInstr);
  IS_FALSE(rIf->valu);

  rIf->valu = 0;
  setFlt(regA, 10.838);
  setFlt(regB, 199.2333);
  runInstruction(machine, leInstr);
  IS_TRUE(rIf->valu);

  rIf->valu = 0;
  setFlt(regB, 10.838);
  runInstruction(machine, leInstr);
  IS_TRUE(rIf->valu);

  setFlt(regA, 299.9993);
  runInstruction(machine, leInstr);
  IS_FALSE(rIf->valu);
}

TEST(runEQ, Machine *machine) {
  const Instr eqInstr = GBC_createT3Instr(GBC_OP_EQ, 0, 1, 2, 0);
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);
  Register *rIf = getRegister(machine, GBC_REG_IF);

  rIf->valu = 0;
  setUint(regA, 5);
  setUint(regB, 5);
  runInstruction(machine, eqInstr);
  IS_TRUE(rIf->valu);

  setUint(regA, 200);
  runInstruction(machine, eqInstr);
  IS_FALSE(rIf->valu);

  rIf->valu = 0;
  setInt(regA, -10);
  setInt(regB, -10);
  runInstruction(machine, eqInstr);
  IS_TRUE(rIf->valu);

  setInt(regA, -3);
  runInstruction(machine, eqInstr);
  IS_FALSE(rIf->valu);

  rIf->valu = 0;
  setFlt(regA, 10.838);
  setFlt(regB, 10.838);
  runInstruction(machine, eqInstr);
  IS_TRUE(rIf->valu);

  setFlt(regA, 299.9993);
  runInstruction(machine, eqInstr);
  IS_FALSE(rIf->valu);
}

TEST(runPUSHPOP, Machine *machine) {
  const Instr pushInstr = GBC_createT1Instr(GBC_OP_PUSH, 0, 1, 0);
  const Instr popInstr = GBC_createT1Instr(GBC_OP_POP, 0, 1, 0);

  const double expectedFloatVal = -0.144423f;
  const int64_t expectedIntVal = -33421;
  const uint64_t expectedUintVal = 883421;

  Register *regA = getRegister(machine, 1);
  uint32_t *stackOffset = getStackOffset(machine);
  *stackOffset = 0;

  setFlt(regA, expectedFloatVal);
  runInstruction(machine, pushInstr);
  IS_TRUE(*stackOffset == 1);

  setUint(regA, expectedUintVal);
  runInstruction(machine, pushInstr);
  IS_TRUE(*stackOffset == 2);

  setInt(regA, expectedIntVal);
  runInstruction(machine, pushInstr);
  IS_TRUE(*stackOffset == 3);

  setUint(regA, 0);
  runInstruction(machine, popInstr);
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == expectedIntVal);

  setFlt(regA, 0); // Different register type
  runInstruction(machine, popInstr);
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == expectedUintVal);

  setUint(regA, 0);
  runInstruction(machine, popInstr);
  IS_TRUE(regA->type == RT_float);
  IS_TRUE(regA->valf == expectedFloatVal);
}

TEST(stackUnderflow, Machine *machine) {
  const Instr popInstr = GBC_createT1Instr(GBC_OP_POP, 0, 1, 0);
  uint32_t *stackOffset = getStackOffset(machine);
  *stackOffset = 0;

  IS_NONZERO_EXIT(runInstruction(machine, popInstr), EXIT_MEM_ERR);
}

TEST(stackOverflow, Machine *machine) {
  const Instr pushInstr = GBC_createT1Instr(GBC_OP_PUSH, 0, 1, 0);
  uint32_t *stackOffset = getStackOffset(machine);
  *stackOffset = GVM_STACK_MAX_REGS;

  IS_NONZERO_EXIT(runInstruction(machine, pushInstr), EXIT_MEM_ERR);
}

TEST(runMOVE, Machine *machine) {
  const Instr moveInstr = GBC_createT2Instr(GBC_OP_MOVE, 0, 1, 2, 0);
  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);

  setUint(regA, 0);
  setFlt(regB, -33.59e-3);
  runInstruction(machine, moveInstr);
  IS_TRUE(regA->type == regB->type);
  IS_TRUE(regA->valf == regB->valf);
}

TEST(runMOVEI, Machine *machine) {
  const Instr moveiInstr0 = GBC_createT1Instr(GBC_OP_MOVEI, 0, 1, 0xAAAA);
  const Instr moveiInstr1 = GBC_createT1Instr(GBC_OP_MOVEI, 1, 1, 0xBBBB);
  const Instr moveiInstr2 = GBC_createT1Instr(GBC_OP_MOVEI, 2, 1, 0xCCCC);
  const Instr moveiInstr3 = GBC_createT1Instr(GBC_OP_MOVEI, 3, 1, 0xDDDD);

  Register *regA = getRegister(machine, 1);
  setInt(regA, 0); // Test type stays the same

  runInstruction(machine, moveiInstr0);
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->valu == 0xAAAA);

  runInstruction(machine, moveiInstr1);
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->valu == 0xBBBBAAAA);

  runInstruction(machine, moveiInstr2);
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->valu == 0xCCCCBBBBAAAA);

  runInstruction(machine, moveiInstr3);
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->valu == 0xDDDDCCCCBBBBAAAA);
}

TEST(runTYPE, Machine *machine) {
  const Instr typeInstrUint = GBC_createT3Instr(GBC_OP_TYPE, 0, 1, 2, 0);
  const Instr typeInstrInt = GBC_createT3Instr(GBC_OP_TYPE, 1, 1, 2, 0);
  const Instr typeInstrFlt = GBC_createT3Instr(GBC_OP_TYPE, 2, 1, 2, 0);
  const Instr typeInstrBad = GBC_createT3Instr(GBC_OP_TYPE, 3, 1, 2, 0);

  Register *regA = getRegister(machine, 1);
  Register *regB = getRegister(machine, 2);

  setUint(regB, 0xDDDDCCCCBBBBAAAA);

  setUint(regA, 0);
  runInstruction(machine, typeInstrInt);
  IS_TRUE(regA->type == RT_int);
  IS_TRUE(regA->vali == regB->vali);

  setUint(regA, 0);
  runInstruction(machine, typeInstrFlt);
  IS_TRUE(regA->type == RT_float);
  IS_TRUE(regA->valf == regB->valf);

  setInt(regA, 0);
  runInstruction(machine, typeInstrUint);
  IS_TRUE(regA->type == RT_uint);
  IS_TRUE(regA->valu == regB->valu);

  IS_NONZERO_EXIT(runInstruction(machine, typeInstrBad), EXIT_BAD_INSTR);
}

TEST(exitCorrectly, Machine *machine) {
  const Instr exitInstr = GBC_createT1Instr(GBC_OP_EXIT, 0, 0, 0);
  const Instr endMarker = 0;

  bool *shouldExit = getExitState(machine);

  *shouldExit = false;
  runInstruction(machine, exitInstr);
  IS_TRUE(*shouldExit);
  *shouldExit = false;
  runInstruction(machine, endMarker);
  IS_TRUE(*shouldExit);
}

TEST(runBadInstr, Machine *machine) {
  const Instr badInstr = 0xDDDDDDDD;
  IS_NONZERO_EXIT(runInstruction(machine, badInstr), EXIT_BAD_INSTR);
}

int main(int argc, char **argv) {
  INIT(argc, argv);

  std_arena *arena = std_dyn_arena();
  std_file *file =
      std_file_open(arena, str(PREBUILT_DIR "/empty_data.gbc"), FOPEN_READ, 0);
  Machine *machine = initVirtualMachine(file);

  RUN(runLOADR, machine);

  MemOffset initrPc = *getProgramCounter(machine);
  RUN(runJUMP, machine);
  RUN(runJMPR, machine);
  *getProgramCounter(machine) = initrPc; // Reset PC after jumps modify it

  RUN(runADD, machine);
  RUN(runSUB, machine);
  RUN(runMUL, machine);
  RUN(runDIV, machine);
  RUN(runMOD, machine);

  RUN(runSHFTI, machine);
  RUN(runSHFT, machine);

  RUN(runLT, machine);
  RUN(runLE, machine);
  RUN(runEQ, machine);

  RUN(runPUSHPOP, machine);
  RUN(stackOverflow, machine);
  RUN(stackUnderflow, machine);

  RUN(runMOVE, machine);
  RUN(runMOVEI, machine);
  RUN(runTYPE, machine);

  bool *shouldExit = getExitState(machine);
  RUN(exitCorrectly, machine);
  *shouldExit = false; // Reset exit state

  RUN(runBadInstr, machine);

  CONCLUDE();
}
