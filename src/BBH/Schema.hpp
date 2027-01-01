#pragma once

#include <Types.hpp>

#include <magic_enum/magic_enum.hpp>

#include <cstdint>
#include <span>

namespace bbh {
    //Returns name of type given as a string
    inline std::string IDName(ID type) {
        return std::string(magic_enum::enum_name(type));
    }

    enum class Field : uint8_t {
        Single,     //one ID
        List,       //dot seperated IDs                                     (ex: groups, parent groups)
        PairBoth,   //every element is an ID                                (ex: spawn remaps)
        PairFirst,  //even elements are IDs                                 (ex: advanced random, sequence)
        Flag,       //'type' when key at selKey is 0, 'alt' is non-zero     (ex: pulse target group/channel)
        ItemType    //multi-value selector                                  (ex: item edit, item compare)
    };

    struct FieldSpecial {
        uint16_t m_key;
        Field    m_field;
        ID       m_type;
        ID       m_alt;
        uint16_t m_selKey;
        bool     m_defines;     //Does the object own the ID
    };
}

#include "Schema.gen.hpp"   //Prevent circular imports