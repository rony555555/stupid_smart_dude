#include <cassert>
#include <cstdio>
#include <cstring>
#include <esp_timer.h>
#include "../stupid_smart_dude/src/motor/motor.h"

using Motor::Fault;

static void assertLatched(Fault expected) {
    assert(!FakeMotor::enabled);
    assert(Motor::fault() == expected);
    assert(std::strlen(Motor::error()) > 0);
    Motor::disable();
    assert(!Motor::enable());
    assert(!Motor::cw());
    assert(!Motor::ccw());
    assert(!Motor::stop());
    assert(!FakeMotor::enabled);
    assert(Motor::fault() == expected);
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const char* scenario = argv[1];
    if (!std::strcmp(scenario, "create-failure")) FakeMotor::createOk = false;
    bool ready = Motor::init(17, 20, 1350, 1500, 1650);
    assert(!FakeMotor::enabled);
    if (!FakeMotor::createOk) {
        assert(!ready);
        assertLatched(Fault::SafetyTimer);
    } else {
        assert(ready);
        if (!std::strcmp(scenario, "attach-failure")) {
            FakeMotor::attachOk = false;
            assert(!Motor::enable());
            assertLatched(Fault::Pwm);
        } else {
            assert(Motor::enable());
            assert(FakeMotor::enabled);
            // Long neutral countdowns must not trip the movement cutoff.
            FakeMotor::now = 7200000000LL;
            FakeMotor::dispatch();
            assert(Motor::fault() == Fault::None);
            if (!std::strcmp(scenario, "arm-failure")) {
                FakeMotor::startOk = false;
                assert(!Motor::ccw());
                assertLatched(Fault::SafetyTimer);
            } else if (!std::strcmp(scenario, "pwm-failure")) {
                FakeMotor::writeOk = false;
                assert(!Motor::ccw());
                assertLatched(Fault::Pwm);
            } else {
                assert(Motor::ccw());
                uint32_t outwardDuty = FakeMotor::lastDuty;
                assert(FakeMotor::timer.active);
                assert(FakeMotor::timer.deadline == FakeMotor::now + Motor::MAX_MOVEMENT_US);
                if (!std::strcmp(scenario, "normal")) {
                    FakeMotor::now += 1300000;
                    assert(Motor::stop());
                    assert(!FakeMotor::timer.active);
                    assert(FakeMotor::lastDuty != outwardDuty);
                    FakeMotor::now += 7200000000LL;
                    FakeMotor::dispatch();
                    assert(FakeMotor::enabled && Motor::fault() == Fault::None);
                    assert(Motor::cw());
                    FakeMotor::now += 1400000;
                    assert(Motor::stop());
                    FakeMotor::now += 1020000;
                    Motor::disable();
                    assert(!FakeMotor::enabled && !FakeMotor::attached);
                    assert(Motor::fault() == Fault::None);
                    assert(Motor::enable());
                } else if (!std::strcmp(scenario, "stop-failure")) {
                    FakeMotor::stopOk = false;
                    assert(!Motor::stop());
                    assertLatched(Fault::SafetyTimer);
                } else if (!std::strcmp(scenario, "stale-callback")) {
                    FakeMotor::now += 1300000;
                    assert(Motor::stop());
                    FakeMotor::timer.args.callback(nullptr);
                    assert(Motor::fault() == Fault::None);
                    assert(Motor::cw());
                    FakeMotor::timer.args.callback(nullptr);
                    assert(FakeMotor::enabled && Motor::fault() == Fault::None);
                    FakeMotor::now += Motor::MAX_MOVEMENT_US;
                    FakeMotor::dispatch();
                    assertLatched(Fault::MovementTimeout);
                } else if (!std::strcmp(scenario, "blocked-stop")) {
                    FakeMotor::duringWrite = [] {
                        FakeMotor::now += Motor::MAX_MOVEMENT_US;
                        FakeMotor::dispatch();
                        assert(!FakeMotor::enabled);
                    };
                    assert(!Motor::stop());
                    assertLatched(Fault::MovementTimeout);
                } else if (!std::strcmp(scenario, "late-stop")) {
                    // Even if the timer task is late, the loop must not report success.
                    FakeMotor::now += 60000000;
                    assert(!Motor::stop());
                    assertLatched(Fault::MovementTimeout);
                } else {
                    if (!std::strcmp(scenario, "return-timeout")) {
                        FakeMotor::now += 1300000;
                        assert(Motor::stop());
                        assert(Motor::cw());
                    } else {
                        assert(!std::strcmp(scenario, "outward-timeout"));
                    }
                    FakeMotor::now += Motor::MAX_MOVEMENT_US - 1;
                    FakeMotor::dispatch();
                    assert(FakeMotor::enabled);
                    // Repeated movement commands must not postpone the deadline.
                    assert(Motor::ccw());
                    FakeMotor::now += 1;
                    FakeMotor::dispatch();
                    // No loop, stop(), or fault() call is needed to cut power.
                    assert(!FakeMotor::enabled);
                    assertLatched(Fault::MovementTimeout);
                }
            }
        }
    }
    std::printf("PASS motor safety: %s\n", scenario);
}
