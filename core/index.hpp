#pragma once
#include "scheduler.hpp"
#include <fstream>
#include <unordered_map>
#include <utility>

class Index final : public TrackSource {
    struct Block {
        std::string first;
        std::uint64_t offset;
        unsigned packed, raw;
    };
    std::ifstream input;
    std::vector<Block> blocks;
    std::unordered_map<std::string,std::string> aliases;
    std::map<std::string,std::shared_ptr<Track>> cache;
    size_t loaded=size_t(-1);
    void load(size_t i);
public:
    explicit Index(const std::string& path);
    std::string resolve(int priority,const std::string& asset) const;
    std::shared_ptr<const Track> find(int priority,const std::string& asset) override;
    std::pair<size_t,size_t> verify();
};
