#include "wifi_config.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace pocket;
    assert(cameraScanState(-1)==CameraScanState::Running);
    assert(cameraScanState(-2)==CameraScanState::Failed);
    assert(cameraScanState(0)==CameraScanState::Complete);
    assert(cameraScanState(12)==CameraScanState::Complete);
    puts("PASS: scan failure is distinct from running or completed empty scan");
}
