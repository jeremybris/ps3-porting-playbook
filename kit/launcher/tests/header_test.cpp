// The compiling step of the setup alone, on a made-up installation: header_test ROOT LLVM.   See header_test.py
#include "../src/prepare.h"
#include <cstdio>
using namespace tmx::ui;
struct Quiet : setup::StepContext { void Progress(double) override {} void Detail(std::string) override {} bool Cancelled() const override { return false; } };
int wmain(int n, wchar_t** a) {
    if (n != 3) return 2; Tools t; t.root = t.data = a[1]; t.llvm = a[2]; t.code = t.root / "tools/code/split"; Quiet q; const std::string r = compile(t, q, 3); printf("%s\n", r.empty() ? "done" : r.c_str()); return !r.empty();
}
