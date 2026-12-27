
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <utility>
#include <string>

class BuildInfo {
public:
    enum class Channel {
        Snapshot, Beta, RC, Release
    };

    inline static const Channel     kChannel      = Channel::Beta;
    inline static const std::string kChannelIter  = "1";

    inline static const std::string kVersionMajor = "2027";
    inline static const std::string kVersionMinor = "0";
    inline static const std::string kVersionPatch = "0";

    static std::string ChannelPrint() {
        switch (kChannel) {
            case Channel::Snapshot: return std::format(" Snapshot ({})", __DATE__);
            case Channel::Beta:     return " Beta " + kChannelIter;
            case Channel::RC:       return " RC "   + kChannelIter;
            case Channel::Release:  return "";
        }
        std::unreachable();
    }
    static std::string Print() {
        return std::format("Xero {}.{}.{}{}", 
            kVersionMajor, kVersionMinor, kVersionPatch, ChannelPrint()
        );
    }
};
