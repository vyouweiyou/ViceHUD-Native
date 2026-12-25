#pragma once
#include "presenter.hpp"
namespace ps5 {
inline Result poll(Event&) { return Result::Unsupported; }
// No verified native interface yet. Never interpret a log write as a host call.
struct Display final : SubtitlePort {
    Result submit(Id, const Line&) override { return Result::Unsupported; }
    bool withdraw(Id) override { return false; }
};
}
