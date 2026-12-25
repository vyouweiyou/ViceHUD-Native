#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstdint>
#include <istream>
#include <memory>

using Id = std::int64_t;
struct Cue {
    Id start, end;
    std::string role, text, original{};
};
struct Track {
    int priority;
    std::vector<Cue> cues;
    const Cue* at(Id ms) const;
};
struct TrackSource {
    virtual std::shared_ptr<const Track> find(int priority,const std::string& asset)=0;
    virtual ~TrackSource()=default;
};
struct Event {
    Id session, seq, instance, ms;
    std::string asset, kind, state, audible, story;
};
enum class Result { Unsupported, Rejected, Submitted, Visible };
struct Line {
    Id instance = -1;
    const Cue* cue = nullptr;
    Id remaining = 0;
    bool paused = false;
    int priority = 4;
    std::string asset;
    Id session = -1;
    std::shared_ptr<const Track> owner{};
};
struct Decision {
    Line before, after;
    std::string reason;
};
class Scheduler {
    struct Playing {
        Line line;
        std::set<Id> skipped;
    };
    std::map<std::string, Track> tracks;
    TrackSource* source=nullptr;
    std::map<Id, Playing> active;
    Id session = -1, sequence = -1;
    Line current;
public:
    explicit Scheduler(std::istream& input);
    explicit Scheduler(TrackSource& db):source(&db){}
    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;
    Decision update(const Event& e);
};
