#include "index.hpp"
#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <zlib.h>

namespace {
void require(bool ok) {
    if (!ok) throw std::runtime_error("invalid or incompatible ViceHUD index");
}
std::string readAt(std::ifstream& in,std::uint64_t pos,size_t len) {
    std::string result(len,'\0');
    in.seekg(static_cast<std::streamoff>(pos));
    require(bool(in.read(result.data(),static_cast<std::streamsize>(len))));
    return result;
}
struct Cursor {
    std::string_view tail;
    std::string_view take(size_t n) {
        require(n<=tail.size());
        auto part=tail.substr(0,n);
        tail.remove_prefix(n);
        return part;
    }
    unsigned num(unsigned n=4) {
        auto bytes=take(n);
        unsigned v=0;
        for(unsigned i=0;i<n;++i) v|=unsigned(static_cast<unsigned char>(bytes[i]))<<(8*i);
        return v;
    }
    std::string field() {
        auto s=take(num(2));
        require(s.find('\0')==s.npos);
        return std::string(s);
    }
};
}

Index::Index(const std::string& path):input(path,std::ios::binary|std::ios::ate) {
    if(!input) throw std::runtime_error("cannot open index");
    auto end=static_cast<std::streamoff>(input.tellg());
    require(end>=24);
    auto header=readAt(input,0,24);
    Cursor h{header};
    require(h.take(8)=="VHUD01LE");
    auto size=h.num(),checksum=h.num(),count=h.num(),links=h.num();
    require(size<=16*1024*1024 && size<=end-24 && count && count<=100000 && links<=100000);
    auto directory=readAt(input,end-size,size);
    require(crc32(0,reinterpret_cast<const Bytef*>(directory.data()),size)==checksum);
    Cursor d{directory};
    require(d.field()=="Veyra-2026.12.7");
    for(unsigned i=0;i<links;++i) {
        auto key=d.field(),value=d.field();
        require(key.size()>1 && !value.empty() && aliases.emplace(key,value).second);
    }
    std::uint64_t pos=24;
    for(unsigned i=0;i<count;++i) {
        auto first=d.field();
        auto packed=d.num(),raw=d.num();
        require(first.size()>1 && (blocks.empty() || blocks.back().first<first));
        require(packed && packed<=300000 && raw && raw<=262144);
        blocks.push_back({first,pos,packed,raw});
        pos+=packed;
    }
    require(d.tail.empty() && pos==static_cast<std::uint64_t>(end-size));
}

void Index::load(size_t i) {
    if (loaded==i) return;
    const auto& block=blocks.at(i);
    auto packed=readAt(input,block.offset,block.packed);
    std::string raw(block.raw,'\0');
    uLongf len=block.raw;
    uLong consumed=block.packed;
    require(uncompress2(reinterpret_cast<Bytef*>(raw.data()),&len,
            reinterpret_cast<const Bytef*>(packed.data()),&consumed)==Z_OK &&
            len==block.raw && consumed==block.packed);
    Cursor c{raw};
    decltype(cache) next;
    while(!c.tail.empty()) {
        auto key=c.field();
        require(key.size()>1 && key[0]>='0' && key[0]<='3');
        require(next.empty() ? key==block.first : key>next.rbegin()->first);
        require(i+1==blocks.size() || key<blocks[i+1].first);
        auto count=c.num();
        require(count && count<=c.tail.size()/14);
        auto track=std::make_shared<Track>();
        track->priority=key[0]-'0';
        track->cues.reserve(count);
        Id last=0;
        for(unsigned j=0;j<count;++j) {
            Cue cue{c.num(),c.num(),c.field(),c.field(),c.field()};
            require(cue.start>=last && cue.end>cue.start);
            last=cue.end;
            track->cues.push_back(std::move(cue));
        }
        next.emplace_hint(next.end(),std::move(key),std::move(track));
    }
    cache.swap(next);
    loaded=i;
}

// NPC inputs may be voice/<8 hex digits>/<8 digit stream>. Others use library IDs.
std::string Index::resolve(int priority,const std::string& asset) const {
    if (priority==1 && asset.starts_with("voice/")) {
        if (asset.size()!=23 || asset[14]!='/') return {};
        auto it=aliases.find("1"+asset.substr(6,8));
        if(it==aliases.end()) return {};
        return "audio_"+it->second+"_"+asset.substr(15);
    }
    if(priority==0 || priority==3) {
        auto it=aliases.find(std::to_string(priority)+asset);
        if(it!=aliases.end()) return it->second;
        if(priority==3) return {};
    }
    return asset;
}
std::shared_ptr<const Track> Index::find(int priority,const std::string& asset) {
    auto key=std::to_string(priority)+asset;
    auto it=std::upper_bound(blocks.begin(),blocks.end(),key,
        [](const auto& name,const auto& b){return name<b.first;});
    if (it==blocks.begin()) return {};
    load(size_t(it-blocks.begin()-1));
    auto match=cache.find(key);
    return match==cache.end()?nullptr:match->second;
}
std::pair<size_t,size_t> Index::verify() {
    size_t tracks=0,cues=0;
    for(size_t i=0;i<blocks.size();++i) {
        load(i);
        tracks+=cache.size();
        for(auto& entry:cache) cues+=entry.second->cues.size();
    }
    return {tracks,cues};
}
