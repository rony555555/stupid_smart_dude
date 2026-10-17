#include <cassert>
#include <climits>
#include <cstdio>
#include "../stupid_smart_dude/src/control/timer.h"
#include "../stupid_smart_dude/src/web/form.h"
#include "../stupid_smart_dude/src/data/data.h"
#include "../stupid_smart_dude/src/activity/history.h"

using namespace Control;

void activate(Timer& timer, uint32_t now = 0, uint32_t duration = 1) {
    assert(timer.start(duration, now) == Result::Started);
    assert(timer.tick(now) == Action::Enable);
    assert(timer.tick(now + 999) == Action::None);
    assert(timer.tick(now + 1000) == Action::Outward);
    assert(timer.tick(now + 2299) == Action::None);
    assert(timer.tick(now + 2300) == Action::Stop);
    assert(timer.phase == Phase::Active);
}

void timerTests() {
    Timer timer;
    assert(timer.start(0, 0) == Result::Invalid);
    assert(timer.start(121, 0) == Result::Invalid);
    assert(timer.start(UINT32_MAX, 0) == Result::Invalid);
    assert(timer.phase == Phase::Idle);
    assert(timer.cancel(0) == Result::Unchanged);
    activate(timer);
    assert(timer.remainingMs(2300) == 60000);
    assert(timer.start(1, 2300) == Result::Unchanged);
    assert(timer.start(1, 3300) == Result::Extended);
    assert(timer.remainingMs(3300) == 60000);
    assert(timer.tick(63299) == Action::None);
    assert(timer.tick(63300) == Action::Homeward);
    assert(timer.start(1, 63300) == Result::Busy);
    assert(timer.cancel(63300) == Result::Busy);
    assert(timer.tick(64699) == Action::None);
    assert(timer.tick(64700) == Action::Stop);
    assert(timer.tick(65719) == Action::None);
    assert(timer.tick(65720) == Action::Disable);
    assert(timer.phase == Phase::Idle);

    Timer startup;
    assert(startup.start(120, 0) == Result::Started);
    assert(startup.remainingMs(0) == 7200000);
    assert(startup.start(1, 0) == Result::Busy);
    assert(startup.cancel(0) == Result::Busy);
    startup.tick(0);
    startup.tick(1000);
    assert(startup.cancel(1000) == Result::Busy);

    Timer cancel;
    activate(cancel, 0, 120);
    assert(cancel.start(1, 2400) == Result::Unchanged);
    assert(cancel.cancel(2500) == Result::Cancelled);
    assert(cancel.remainingMs(2500) == 0);
    assert(cancel.tick(2500) == Action::Homeward);
    assert(cancel.tick(3900) == Action::Stop);
    assert(cancel.tick(4920) == Action::Disable);
    assert(cancel.cancel(5000) == Result::Unchanged);

    for (uint32_t base : {UINT32_MAX - 500, UINT32_MAX - 3000, UINT32_MAX - 63000}) {
        Timer wrapped;
        activate(wrapped, base);
        assert(wrapped.remainingMs(base + 2300) == 60000);
        assert(wrapped.tick(base + 62299) == Action::None);
        assert(wrapped.tick(base + 62300) == Action::Homeward);
        assert(wrapped.tick(base + 63700) == Action::Stop);
        assert(wrapped.tick(base + 64720) == Action::Disable);
    }
    Timer expired;
    activate(expired);
    assert(expired.start(1, 62300) == Result::Busy);
    expired.fail();
    assert(expired.start(1, 70000) == Result::Fault);
    assert(expired.cancel(70000) == Result::Fault);
    assert(expired.tick(70000) == Action::None);
    assert(expired.remainingMs(70000) == 0);
    Timer maximum;
    activate(maximum, 0, 120);
    assert(maximum.tick(7202299) == Action::None);
    assert(maximum.tick(7202300) == Action::Homeward);
    std::puts("PASS timer limits, exact transitions, extend-only, cancellation, faults, wraparound");
}

void inputTests() {
    uint32_t number;
    assert(Validation::unsignedNumber("4294967295", UINT32_MAX, number) && number == UINT32_MAX);
    for (const char* value : {"", "-1", "+1", "1.5", " 1", "1 ", "12x", "4294967296", "999999999999999"}) {
        assert(!Validation::unsignedNumber(value, UINT32_MAX, number));
    }
    assert(!Validation::unsignedNumber(nullptr, 120, number));
    uint16_t minute;
    assert(Validation::timeOfDay("0:00", minute) && minute == 0);
    assert(Validation::timeOfDay("09:03", minute) && minute == 543);
    assert(Validation::timeOfDay("23:59", minute) && minute == 1439);
    for (const char* value : {"24:00", "12:60", "12:3", "1:000", "01:00x", "-1:00", "aa:bb", "00:00:00"}) {
        assert(!Validation::timeOfDay(value, minute));
    }
    Form form;
    assert(form.parse("revision=boot-1&time=09%3A03&duration=120&enabled=1"));
    assert(form.size() == 4 && strcmp(form.get("time"), "09:03") == 0);
    assert(form.get("index") == nullptr);
    for (const char* value : {"", "x", "=x", "x=1&", "x=1&&y=2", "x=1&x=2", "x=%00", "x=%0A", "x=%FF", "x=%2", "x=%zz",
                              "a=1&b=2&c=3&d=4&e=5&f=6&g=7", "abcdefghijklmnop=x"}) {
        assert(!form.parse(value));
    }
    std::puts("PASS strict numeric, time, form encoding, duplicate and bounded field validation");
}

void clockTests() {
    ScheduleClock clock;
    assert(!clock.advance(126, 100, 360));
    assert(!clock.advance(126, 100, 360));
    assert(clock.advance(126, 100, 361));
    assert(!clock.advance(126, 100, 360));
    assert(!clock.advance(126, 100, 361));
    assert(clock.advance(126, 100, 420));
    assert(clock.advance(126, 101, 420));
    assert(clock.advance(127, 0, 0));
    assert(!clock.isFuture(126, 101, 421));
    assert(clock.isFuture(127, 0, 1));
    std::puts("PASS cold-boot suppression, once-per-minute, backward clock, hour/day/year changes");
}

void storageTests() {
    FakeNvs::reset();
    DataManager data;
    assert(data.begin() && data.getScheduleCount() == 0);
    assert(data.addSchedule("9:03", 120, true));
    assert(data.getSchedule(0).timeOfDay == "09:03");
    assert(data.getRevision() == 1);
    assert(!data.addSchedule("24:00", 1, true));
    assert(!data.addSchedule("09:00", 0, true));
    assert(!data.addSchedule("09:00", 121, true));
    assert(!data.updateSchedule(99, "09:00", 1, true));
    assert(data.getScheduleCount() == 1);
    DataManager reboot;
    assert(reboot.begin() && reboot.getScheduleCount() == 1);
    assert(reboot.updateSchedule(0, "10:00", 60, false));
    assert(!reboot.getSchedule(0).enabled);
    FakeNvs::failWrite = true;
    assert(!reboot.removeSchedule(0));
    assert(reboot.getScheduleCount() == 1 && reboot.getRevision() == 1);
    assert(!reboot.getError().isEmpty());
    DataManager afterFailedSave;
    assert(afterFailedSave.begin() && afterFailedSave.getSchedule(0).timeOfDay == "10:00");
    FakeNvs::failWrite = false;
    assert(reboot.removeSchedule(0));
    DataManager empty;
    assert(empty.begin() && empty.getScheduleCount() == 0);
    for (int i = 0; i < 32; ++i) assert(empty.addSchedule("07:00", 1, true));
    assert(!empty.addSchedule("07:00", 1, true));
    assert(empty.getScheduleCount() == 32);

    FakeNvs::reset();
    FakeNvs::values = {{"count", "2"}, {"s0", "5:40,70,1"}, {"s1", "17:45,75,0"}};
    DataManager legacy;
    assert(legacy.begin() && legacy.getScheduleCount() == 2);
    assert(legacy.getSchedule(0).timeOfDay == "05:40");
    assert(legacy.removeSchedule(1) && legacy.removeSchedule(0));
    assert(FakeNvs::values.at("s0") == "5:40,70,1");
    DataManager migrated;
    assert(migrated.begin() && migrated.getScheduleCount() == 0);
    for (const char* corrupt : {"", "v2\n", "v1\n12:00,0,1\n", "v1\n24:00,1,1\n", "v1\n12:00,1,1",
                                "v1\n12:00,1,maybe\n", "v1\nbroken\n"}) {
        FakeNvs::values["schedules_v1"] = corrupt;
        DataManager broken;
        assert(!broken.begin());
        assert(!broken.isReady() && broken.getScheduleCount() == 0);
        assert(!broken.addSchedule("12:00", 1, true));
        assert(FakeNvs::values.at("schedules_v1") == corrupt);
    }
    FakeNvs::reset();
    FakeNvs::failOpen = true;
    DataManager unavailable;
    assert(!unavailable.begin() && !unavailable.getError().isEmpty());
    std::puts("PASS actual data layer: migration, persistence, empty lists, save failure rollback, corruption, capacity");
}

void activityTests() {
    Activity::History history;
    assert(history.size() == 0 && history.latestId() == 0 && history.newest(0) == nullptr);
    assert(!history.add(0, 0, Activity::Level::Info, false, nullptr));
    assert(!history.add(0, 0, Activity::Level::Info, false, ""));
    char tooLong[161];
    memset(tooLong, 'x', 160);
    tooLong[160] = '\0';
    assert(!history.add(0, 0, Activity::Level::Info, false, tooLong));
    assert(history.latestId() == 0);
    assert(history.add(0, 10, Activity::Level::Info, false, "Boot before clock sync"));
    assert(history.newest(0)->epoch == 0 && history.newest(0)->uptimeSeconds == 10);
    assert(history.add(1792234800, 4294967296ULL, Activity::Level::Warning, true, "Schedules paused"));
    assert(history.newest(0)->id == 2 && history.newest(0)->notify);
    assert(history.newest(0)->uptimeSeconds == 4294967296ULL);
    assert(history.newest(1)->epoch == 0);
    for (int i = 3; i <= 100; ++i) assert(history.add(1792234000, i, Activity::Level::Info, false, "Event"));
    assert(history.size() == 100 && history.newest(99)->id == 1 && history.newest(100) == nullptr);
    assert(history.add(1792233900, 101, Activity::Level::Error, true, "New event after backward clock correction"));
    assert(history.size() == 100 && history.latestId() == 101 && history.newest(99)->id == 2);
    for (size_t i = 0; i < history.size(); ++i) assert(history.newest(i)->id == 101 - i);
    Activity::History reboot;
    assert(reboot.size() == 0 && reboot.latestId() == 0);
    assert(reboot.add(0, 0, Activity::Level::Info, false, "New boot"));
    assert(reboot.newest(0)->id == 1);

    Activity::Completion completion;
    Timer timer;
    auto command = timer.start(1, 0);
    completion.command(command);
    auto tick = [&](uint32_t now) {
        Phase before = timer.phase;
        timer.tick(now);
        return completion.normal(before, timer.phase);
    };
    assert(!tick(0) && !tick(1000) && !tick(2300));
    assert(!tick(62300));  // Expiry is not completion: the return still has to finish.
    assert(!tick(63700) && !tick(64719));
    assert(tick(64720));
    assert(!tick(64721));  // No duplicate idle-loop notifications.
    completion.command(timer.start(1, 70000));
    assert(!tick(70000) && !tick(71000) && !tick(72300));
    completion.command(timer.cancel(72400));
    assert(!tick(72400) && !tick(73800) && !tick(74820));
    completion.command(timer.start(1, 80000));
    assert(!tick(80000) && !tick(81000) && !tick(82300));
    timer.fail();
    assert(!tick(150000));
    std::puts("PASS activity: 100-entry capacity, eviction, timestamp/uptime, ID order, reboot, completion vs cancellation/fault");
}

int main() {
    timerTests();
    inputTests();
    clockTests();
    storageTests();
    activityTests();
    std::puts("All native tests passed.");
}
