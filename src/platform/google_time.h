#pragma once
#include "windows_util.h"
#include <cstdint>
#include <memory>

namespace dayapp {
struct GoogleClockReading {
    std::int64_t utcMilliseconds=0;
    std::uint64_t sampleAgeMilliseconds=0;
    bool synchronized=false,syncing=false,httpsFallback=false;
    std::wstring error;
};
class GoogleClock {
    struct State;
    std::shared_ptr<State> state_;
public:
    GoogleClock();
    ~GoogleClock();
    void sync(bool force=false);
    GoogleClockReading read()const;
};
}
