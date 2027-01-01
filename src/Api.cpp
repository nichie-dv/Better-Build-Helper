//Definitions for the functions declared in include/BetterBuildHelper.hpp
#define GEODE_DEFINE_EVENT_EXPORTS
#include <BetterBuildHelper.hpp>

#include "BBH/BetterBH.hpp"

geode::Result<std::string> bbh::api::remapObjects(std::string const& objects) {
    auto& manager = BBHManager::get();
    return manager.remap(objects, manager.m_settings.m_options);
}

geode::Result<std::string> bbh::api::remapObjectsWith(std::string const& objects, bbh::Options options) {
    return BBHManager::get().remap(objects, options);
}

geode::Result<cocos2d::CCArray*> bbh::api::buildHelper(cocos2d::CCArray* objects) {
    return BBHManager::get().buildHelper(objects);
}

geode::Result<int> bbh::api::nextFree(bbh::ID type) {
    return BBHManager::get().nextFree(type);
}

geode::Result<bbh::api::IDLists> bbh::api::preview(cocos2d::CCArray* objects) {
    auto& manager = BBHManager::get();
    return manager.preview(objects, manager.m_settings.m_options);
}

geode::Result<bbh::Options> bbh::api::getOptions() {
    return geode::Ok(BBHManager::get().m_settings.m_options);
}

geode::Result<> bbh::api::setOptions(bbh::Options options) {
    auto& manager = BBHManager::get();
    manager.m_settings.m_options = options;
    manager.save();
    return geode::Ok();
}
