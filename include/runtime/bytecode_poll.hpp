#pragma once
#include "bytecode.hpp"

#ifdef SE_JIT

namespace BytecodePoll {

/// Runs the slice of a script that only polls ("forever, if <key pressed>") without entering native code, which
/// loads every live variable on the way in and writes them back on the way out. Nothing is written to the thread
/// or its variables until the slice yields, so when it turns out to do more than that, it returns false
/// with everything as it was and the caller runs the slice from the start.
bool runSlice(BytecodeThread &thread);

} // namespace BytecodePoll

#endif
