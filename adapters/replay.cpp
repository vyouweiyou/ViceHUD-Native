#include "scheduler.hpp"
#include "index.hpp"
#include "ps5.hpp"
#include "json.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <limits>

using Json=nlohmann::json;
struct LogDisplay final : SubtitlePort {
    Json actions=Json::array();
    Line owned{};
    Id active=0;
    Result submit(Id token, const Line& line) override {
        auto role=line.cue->role;
        if (role.empty() && line.priority==0) role="警务语音";
        actions.push_back({{"op","submit"},{"token",token},{"session",line.session},
            {"instance",line.instance},{"asset",line.asset},{"cue_start_ms",line.cue->start},
            {"remaining_ms",line.remaining},{"paused",line.paused},{"role",role},
            {"text",line.cue->text},{"original",line.cue->original},{"result","Submitted"}});
        owned=line;
        active=token;
        return Result::Submitted;
    }
    bool withdraw(Id token) override {
        if (!active || token!=active) return false;
        actions.push_back({{"op","withdraw"},{"token",token},{"session",owned.session},
            {"instance",owned.instance},{"asset",owned.asset}});
        active=0;
        owned={};
        return true;
    }
};
const char* label(Result r) {
    switch(r) {
        case Result::Submitted: return "Submitted";
        case Result::Visible: return "Visible";
        case Result::Rejected: return "Rejected";
        case Result::Unsupported: return "Unsupported";
    }
    throw std::logic_error("unrecognized result");
}
Event parse(const Json& j) {
    auto num=[&](const char* key) {
        auto& n=j.at(key);
        if (!n.is_number_integer() || n<0 ||
            (n.is_number_unsigned() && n.get<uint64_t>()>uint64_t(std::numeric_limits<Id>::max())))
            throw std::runtime_error(key);
        return n.get<Id>();
    };
    Event e{};
    e.session=num("session");
    e.seq=num("seq");
    e.state=j.at("state").get<std::string>();
    if (e.state=="reset") {e.story="hidden"; return e;}
    e.instance=num("instance");
    e.ms=num("position_ms");
    e.asset=j.at("asset").get<std::string>();
    e.kind=j.at("kind").get<std::string>();
    e.story=j.at("story").get<std::string>();
    e.audible=j.at("audible").get<std::string>();
    if (e.asset.empty() || (e.state!="playing" && e.state!="paused" && e.state!="stopped") ||
        (e.story!="visible" && e.story!="hidden" && e.story!="unknown") ||
        (e.audible!="yes" && e.audible!="no" && e.audible!="unknown"))
        throw std::runtime_error("invalid snapshot");
    return e;
}
int main(int argc,char** argv) {
    int row=0;
    try {
        if (argc==3 && std::string(argv[1])=="--verify") {
            Index index(argv[2]);
            auto [tracks,cues]=index.verify();
            std::cout<<Json{{"tracks",tracks},{"cues",cues}}.dump()<<'\n';
            return 0;
        }
        const bool stub=argc==4 && std::string(argv[3])=="--ps5-stub";
        if (argc!=3 && !stub) throw std::runtime_error("usage: replay catalog.tsv|catalog.vhi events.jsonl [--ps5-stub]");
        std::ifstream events(argv[2]);
        if (!events) throw std::runtime_error("cannot open input");
        std::unique_ptr<Index> index;
        std::unique_ptr<Scheduler> scheduler;
        if (std::string(argv[1]).ends_with(".vhi")) {
            index=std::make_unique<Index>(argv[1]);
            scheduler=std::make_unique<Scheduler>(*index);
        } else {
            std::ifstream catalog(argv[1]);
            scheduler=std::make_unique<Scheduler>(catalog);
        }
        LogDisplay log;
        ps5::Display unavailable;
        SubtitlePort& output=stub ? static_cast<SubtitlePort&>(unavailable) : log;
        Presenter presenter(output);
        Result status=Result::Unsupported;
        std::string s;
        while (std::getline(events,s)) {
            ++row;
            auto input=Json::parse(s);
            auto e=parse(input);
            if (index && e.state!="reset") {
                int priority=e.kind=="police"?0:e.kind=="npc"?1:e.kind=="radio"?2:3;
                e.asset=index->resolve(priority,e.asset);
            }
            auto decision=scheduler->update(e);
            bool ack=false;
            log.actions.clear();
            if (decision.reason!="stale") {
                status=presenter.update(decision.after);
                if (!stub && input.contains("visible_token")) {
                    const auto& id=input.at("visible_token");
                    if (!id.is_number_unsigned() || id.get<uint64_t>()>uint64_t(std::numeric_limits<Id>::max()))
                        throw std::runtime_error("invalid visible_token");
                    // Only a request from an earlier snapshot can have feedback.
                    ack=log.actions.empty() && presenter.visible(id.get<Id>());
                    if (ack) status=Result::Visible;
                }
            }
            Json j={{"session",e.session},{"seq",e.seq},{"instance",e.instance},{"kind",e.kind},
                {"asset",e.asset},{"position_ms",e.ms},{"reason",decision.reason},{"actions",log.actions},
                {"adapter",stub?"ps5-stub":"simulation"},{"ack_accepted",ack},
                {"display",decision.after.cue || status==Result::Rejected ? label(status) : "Idle"},
                {"monotonic_us",std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count()}};
            std::cout<<j.dump()<<'\n';
        }
        if (events.bad() || !row) throw std::runtime_error("empty or unreadable events");
    } catch (const std::exception& ex) {
        std::cerr<<"replay row "<<row<<": "<<ex.what()<<'\n';
        return 1;
    }
}
