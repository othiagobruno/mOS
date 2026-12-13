/* mOS — substitui o swift/Basic/Assertions.h do compilador na build do libswiftDemangle (tools/build-libswift-real.sh).
 * O original puxa o LLVM inteiro (llvm::function_ref, raw_ostream). O SwiftDemangle.cpp e o MangleHack.cpp só o
 * incluem e não usam nenhuma das macros (ASSERT, ABORT...). Ficam com o assert do C. */
#pragma once
#include <cassert>
