#include "tests.h"

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    runThresholdTests();
    runStateMachineTests();
    runTouchGestureTests();
    return UNITY_END();
}
