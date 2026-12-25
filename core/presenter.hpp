#pragma once
#include "scheduler.hpp"

// The adapter must correlate each accepted request with this unique token.
// withdraw() acknowledges removal of this request only, never global subtitles.
struct SubtitlePort {
    virtual Result submit(Id token, const Line& line) = 0;
    virtual bool withdraw(Id token) = 0;
    virtual ~SubtitlePort() = default;
};

class Presenter {
    SubtitlePort& port;
    Line target{};
    Id serial=0, owned=0;
    int attempts=0;
    Result status=Result::Unsupported;
    bool retiring=false;
public:
    explicit Presenter(SubtitlePort& p):port(p){}
    bool visible(Id token) {
        if (!owned || token!=owned || retiring) return false;
        status=Result::Visible;
        return true;
    }
    Result update(const Line& next) {
        const bool changed=target.session!=next.session || target.instance!=next.instance ||
                           target.cue!=next.cue || target.paused!=next.paused;
        if (changed || retiring) {
            if (owned && !port.withdraw(owned)) {
                retiring=true;
                return Result::Rejected;
            }
            retiring=false;
            owned=0;
            attempts=0;
            target=next;
            status=Result::Unsupported;
        }
        if (!next.cue || owned || attempts>=2 || (attempts && status==Result::Unsupported))
            return status;
        ++attempts;
        status=port.submit(++serial,next);
        if (status==Result::Submitted || status==Result::Visible) owned=serial;
        return status;
    }
};
