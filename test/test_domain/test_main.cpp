#include "tests.h"

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    runThresholdTests();
    runStateMachineTests();
    runTouchGestureTests();
    runBackoffTests();
    return UNITY_END();
}
