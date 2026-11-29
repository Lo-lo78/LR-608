// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_core/juce_core.h>
namespace lr608::engineTheme
{
inline juce::File file()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Lo-lo78").getChildFile("LR-608").getChildFile("keyboard-themes.xml");
}
inline bool load(const juce::String& key, const juce::File& location = file())
{
    if (auto xml = juce::XmlDocument::parse(location); xml && xml->hasTagName("KEYBOARD_THEMES"))
        for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
            if (child->hasTagName("GRID") && child->getStringAttribute("id") == key)
                return child->getBoolAttribute("keyboard", false);
    return false;
}
inline bool save(const juce::String& key, bool keyboard, const juce::File& location = file())
{
    if (key.isEmpty()) return false;
    auto xml = juce::XmlDocument::parse(location);
    if (!xml || !xml->hasTagName("KEYBOARD_THEMES")) xml = std::make_unique<juce::XmlElement>("KEYBOARD_THEMES");
    juce::XmlElement* entry = nullptr;
    for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
        if (child->hasTagName("GRID") && child->getStringAttribute("id") == key) { entry = child; break; }
    if (!entry) { entry = xml->createNewChildElement("GRID"); entry->setAttribute("id", key); }
    entry->setAttribute("keyboard", keyboard ? 1 : 0);
    if (location.getParentDirectory().createDirectory().failed()) return false;
    return location.replaceWithText(xml->toString());
}
}
