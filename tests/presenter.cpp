#include "presenter.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

void check(bool ok) {
    if (!ok) throw std::runtime_error("subtitle lifecycle failed");
}
struct FakePort final: SubtitlePort {
    Result response=Result::Submitted;
    Id last=0, removed=0, duration=0;
    bool allowRemove=true;
    Result submit(Id token,const Line& line) override {
        last=token;
        duration=line.remaining;
        return response;
    }
    bool withdraw(Id token) override {
        check(token==last);
        removed=token;
        return allowRemove;
    }
};
int main() {
    std::istringstream lines("asset\tkind\tstart_ms\tend_ms\trole\ttext\n"
                             "A\tpolice\t0\t2000\t调度\t收到，正在派遣附近警员。\n");
    Scheduler scheduler(lines);
    FakePort port;
    Presenter display(port);
    Event e{1,0,1,0,"A","police","playing","yes","hidden"};
    auto step=[&] { ++e.seq; return display.update(scheduler.update(e).after); };
    check(step()==Result::Submitted && port.duration==2000);
    for(int i=0;i<60;++i) check(step()==Result::Submitted);
    check(port.last==1 && !display.visible(99));
    e.story="visible";
    step();
    check(port.removed==1 && !display.visible(1));
    e.story="hidden";
    step();
    check(port.last==1);
    ++e.instance;
    check(step()==Result::Submitted && !display.visible(1));
    check(display.visible(2) && step()==Result::Visible);
    port.allowRemove=false;
    ++e.instance;
    check(step()==Result::Visible && port.last==2);
    e.instance=2;
    e.state="stopped";
    check(step()==Result::Rejected && port.last==2 && !display.visible(2));
    e.instance=3;
    e.state="playing";
    port.allowRemove=true;
    port.response=Result::Rejected;
    for(int i=0;i<10;++i) check(step()==Result::Rejected);
    check(port.last==4);
    e.state="stopped";
    step();
    e.state="playing";
    ++e.instance;
    port.response=Result::Unsupported;
    for(int i=0;i<10;++i) check(step()==Result::Unsupported);
    check(port.last==5);
    e.state="stopped";
    step();
    e.state="playing";
    ++e.instance;
    port.response=Result::Rejected;
    check(step()==Result::Rejected);
    port.response=Result::Submitted;
    e.ms=750;
    check(step()==Result::Submitted && port.duration==1250);
    e.ms=2000;
    step();
    check(port.removed==7 && !display.visible(7));
    std::cout<<"PASS simulated display lifecycle\n";
}
