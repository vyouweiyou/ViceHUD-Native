#include "scheduler.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <stdexcept>
#include <string_view>

namespace {
int rankOf(std::string_view kind) {
    constexpr std::array kinds{"police","npc","radio","music"};
    auto i = std::find(kinds.begin(), kinds.end(), kind);
    if (i == kinds.end()) throw std::runtime_error("invalid kind");
    return static_cast<int>(i - kinds.begin());
}
Id number(const std::string& s) {
    Id v{};
    auto end = s.data()+s.size();
    auto r = std::from_chars(s.data(),end,v);
    if (r.ec != std::errc{} || r.ptr != end || v < 0)
        throw std::runtime_error("invalid timestamp");
    return v;
}
bool utf8(std::string_view s) {
    for (size_t i=0; i<s.size();) {
        unsigned char b=s[i++];
        if (b<128) {
            if (b<32 && b!='\t') return false;
            continue;
        }
        if (b<194 || b>244) return false;
        int n=b<224 ? 1 : b<240 ? 2 : 3;
        unsigned cp=b & (63u >> n);
        for (int j=0;j<n;++j) {
            if (i==s.size()) return false;
            unsigned char x=s[i++];
            if ((x&192)!=128) return false;
            cp=(cp<<6)|(x&63);
        }
        if ((n==2 && cp<2048) || (n==3 && cp<65536) ||
            (cp>=0xd800 && cp<=0xdfff) || cp>0x10ffff) return false;
    }
    return true;
}
}

Scheduler::Scheduler(std::istream& input) {
    std::string s;
    int row=0;
    while (std::getline(input,s)) {
        ++row;
        if (s.ends_with('\r')) s.pop_back();
        if (row==1 && s=="asset\tkind\tstart_ms\tend_ms\trole\ttext") continue;
        if (row==1 || !utf8(s) || std::count(s.begin(),s.end(),'\t')!=5)
            throw std::runtime_error("invalid TSV row "+std::to_string(row));
        std::array<std::string,6> f;
        size_t p=0;
        for (auto& field:f) {
            auto end=s.find('\t',p);
            field=s.substr(p,end-p);
            p=end+1;
        }
        auto priority=rankOf(f[1]);
        Cue c{number(f[2]),number(f[3]),f[4],f[5]};
        auto& t=tracks[f[0]];
        if (f[0].find_first_not_of(' ')==std::string::npos || c.text.empty() ||
            c.start>=c.end || (!t.cues.empty() && t.priority!=priority))
            throw std::runtime_error("invalid cue or conflicting kind at row "+std::to_string(row));
        t.priority=priority;
        t.cues.push_back(c);
    }
    if (tracks.empty() || input.bad()) throw std::runtime_error("empty or unreadable catalog");
    for (auto& [asset,t]:tracks) {
        std::sort(t.cues.begin(),t.cues.end(),[](auto& a,auto& b){return a.start<b.start;});
        Id end=0;
        for (auto& c:t.cues) {
            if (c.start<end) throw std::runtime_error("overlap: "+asset+" @ "+std::to_string(c.start));
            end=c.end;
        }
    }
}
const Cue* Track::at(Id ms) const {
    auto i=std::upper_bound(cues.begin(),cues.end(),ms,
        [](Id pos,const Cue& c){return pos<c.start;});
    if (i==cues.begin()) return nullptr;
    --i;
    return ms<i->end ? &*i : nullptr;
}
Decision Scheduler::update(const Event& e) {
    Line old=current;
    if (e.session<session || (e.session==session && e.seq<=sequence))
        return {old,old,"stale"};
    if (session!=e.session || e.state=="reset") {
        active.clear();
        current={};
        session=e.session;
    }
    sequence=e.seq;
    std::string reason=e.state;
    if (e.state=="stopped") {
        auto found=active.find(e.instance);
        if (found!=active.end() && found->second.line.asset==e.asset)
            active.erase(found);
        else reason="unmatched_stop";
    }
    else if (e.state!="reset") {
        int priority=rankOf(e.kind);
        // Radio speech and lyrics share the single tuned station.
        if (priority>=2) {
            std::erase_if(active,[&](const auto& entry) {
                return entry.first!=e.instance && entry.second.line.priority>=2;
            });
        }
        auto& player=active[e.instance];
        if (player.line.asset!=e.asset) player.skipped.clear();
        bool frozen=e.state=="paused";
        const Cue* cue=nullptr;
        std::shared_ptr<const Track> owner;
        const Track* track=nullptr;
        if (source) {
            if (player.line.asset==e.asset && player.line.priority==priority)
                owner=player.line.owner;
            if (!owner) owner=source->find(priority,e.asset);
            track=owner.get();
        } else {
            auto found=tracks.find(e.asset);
            if (found!=tracks.end()) track=&found->second;
        }
        if (!track || track->priority!=priority) reason="unknown_asset";
        else cue=track->at(e.ms);
        if (!cue && reason!="unknown_asset") reason="gap";
        if (cue && cue->text.empty()) {
            cue=nullptr;
            reason="no_translation";
        }
        if (cue && e.audible!="yes") {
            cue=nullptr;
            reason="audible_"+e.audible;
        }
        player.line={e.instance,cue,cue ? cue->end-e.ms : 0,frozen,priority,e.asset,e.session,owner};
    }
    Line best;
    for (auto& [id,p]:active) {
        auto& l=p.line;
        if (!l.cue) continue;
        if (e.story=="visible" && l.priority<=1) p.skipped.insert(l.cue->start);
        if (e.story!="hidden") continue;
        if (p.skipped.contains(l.cue->start)) {
            if (id==e.instance) reason="skipped";
            continue;
        }
        if (l.priority<best.priority || (l.priority==best.priority && id==current.instance))
            best=l;
    }
    if (e.story!="hidden") reason="story_"+e.story;
    current=best;
    return {old,best,reason};
}
