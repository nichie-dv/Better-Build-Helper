#pragma once

//Public API for Better Build Helper.
//
//Add this mod as a dependency in your mod.json and call the functions in bbh::api
//every call then returns an Err.

#include <Geode/loader/EventExport.hpp>
#include <Geode/Result.hpp>

#include "Types.hpp"

#include <string>
#include <vector>

namespace cocos2d { class CCArray; }


#define BBH_MOD_ID "nichie.better-build-helper"

namespace bbh::api {
    //Old IDs for each ID type
    using IDLists = std::array<std::vector<int>, bbh::kIDCount>;

    //Remaps an object string (GD copy/paste format) against the IDs used in the open editor level with the user's current settings
    GEODE_EVENT_EXPORT_ID(geode::Result<std::string>, remapObjects,
        (std::string const& objects), (objects),
        std::string(BBH_MOD_ID "/remapObjects"));

    //Same with your own options
    GEODE_EVENT_EXPORT_ID(geode::Result<std::string>, remapObjectsWith,
        (std::string const& objects, bbh::Options options), (objects, options),
        std::string(BBH_MOD_ID "/remapObjectsWith"));

    //Runs Better Build Helper on objects in the open editor
    //The objects are replaced and the returned array holds their copies
    GEODE_EVENT_EXPORT_ID(geode::Result<cocos2d::CCArray*>, buildHelper,
        (cocos2d::CCArray* objects), (objects),
        std::string(BBH_MOD_ID "/buildHelper"));

    //Lowest ID of a type that nothing in the open level uses (respects that type's offset)
    GEODE_EVENT_EXPORT_ID(geode::Result<int>, nextFree,
        (bbh::ID type), (type),
        std::string(BBH_MOD_ID "/nextFree"));

    //The old IDs of each type that buildHelper would remap without changing anything
    GEODE_EVENT_EXPORT_ID(geode::Result<IDLists>, preview,
        (cocos2d::CCArray* objects), (objects),
        std::string(BBH_MOD_ID "/preview"));

    //The user's current settings
    GEODE_EVENT_EXPORT_ID(geode::Result<bbh::Options>, getOptions,
        (), (),
        std::string(BBH_MOD_ID "/getOptions"));

    //Replaces the user's settings and saves them
    GEODE_EVENT_EXPORT_ID(geode::Result<>, setOptions,
        (bbh::Options options), (options),
        std::string(BBH_MOD_ID "/setOptions"));
}
