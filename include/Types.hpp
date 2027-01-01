#pragma once

#include <array>
#include <cstdint>
#include <cstddef>

#include <string>
#include <string_view>


namespace bbh {

    //Remap IDs
    enum class ID : uint8_t {
        None,
        Group,
        Item,
        Timer,
        Collision,
        Area,
        Enter,
        Gradient,
        Control,
        Link,
        Keyframe,
        SFXGroup,
        SFXUnique,
        Force,

        eCount  //Marker for last remapped id type (not a real type)
    };

    //Count of all IDs
    constexpr size_t kIDCount = static_cast<size_t>(ID::eCount);

    inline constexpr std::array<ID, kIDCount> kIDs = [] {
        std::array<ID, kIDCount> out{};

        for (size_t i = 0; i < kIDCount; ++i) { out[i] = static_cast<ID>(i); }
        return out;
    }();

    //Policy of remap ID
    enum class Policy : uint8_t {
        Off,            //None
        Owned,          //IDs that exist on that object     (ex: block with a group 1)
        Target,         //IDs that the object targets       (ex: move trigger targeting group 1)
        All             //Owned and Targeted
    };

    //Option structure for a single ID type
    struct RemapOptions {
        Policy m_policy = Policy::Off;      //ID policy
        int m_offset = 1;                   //lowest ID new value can use
        bool m_consecutive = false;         //must be consecutive values
    };

    //Options for all ID types
    struct Options {
        std::array<RemapOptions, kIDCount> m_remaps{};                              //Remap options

        bool m_preserveParentGroups = true;                                         //Adds a temporary pointer to the p group and makes that object the new p group after remap

        RemapOptions& operator[](ID i) { return m_remaps[static_cast<size_t>(i)]; } //Simplifies options.m_remaps[static_cast<size_t>(ID::Type)] = options[ID::Type]

        bool isNone() { return (*this)[ID::None].m_policy != Policy::Off; }                                 //None selected: nothing is remapped, but the other policies are kept for when it's turned off
        bool isEnabled(ID i) { return i != ID::None && !isNone() && (*this)[i].m_policy != Policy::Off; }   //Whether a type gets remapped, taking None into account

        //Sets default option settings
        static Options defaults() {
            Options o;

            for (auto i : {
                ID::Group,
                ID::Collision,
                ID::Area,
                ID::Enter,
                ID::Gradient,
                ID::Control,
                ID::Link,
                ID::Keyframe
            }) { o[i].m_policy = Policy::Owned; }

            //An object can't own an item or timer
            o[ID::Item].m_policy = Policy::Target;
            o[ID::Timer].m_policy = Policy::Target;
            
            return o;
        }
    };
}