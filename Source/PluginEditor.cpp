// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"
#include "MousePageLayout.h"
#include "GeneratedPages.h"
#include "GeneratedParameters.h"
#include "ScreenReaderAnnouncer.h"
#include "ParameterSearchKey.h"
#include "SlotGridNavigation.h"
#include <BinaryData.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace
{

constexpr auto lr608Version = "1.0.0";
constexpr auto lr608ReleaseDate = "10 December 2026";
constexpr auto lr608ProjectUrl = "https://github.com/Lo-lo78/LR-608";
constexpr auto lr608ContactEmail = "vmanolo301@gmail.com";

juce::File gridSettingsFile()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Lo-lo78")
        .getChildFile ("LR-608");
    return directory.getChildFile ("settings.xml");
}

int loadGridRowsPreference()
{
    const auto file = gridSettingsFile();
    if (! file.existsAsFile())
        return 8;

    juce::XmlDocument document (file);
    if (auto xml = document.getDocumentElement())
        if (xml->hasTagName ("SETTINGS"))
            return juce::jmax (1, xml->getIntAttribute ("gridRows", 8));

    return 8;
}

void saveGridRowsPreference (int rows)
{
    const auto file = gridSettingsFile();
    file.getParentDirectory().createDirectory();

    std::unique_ptr<juce::XmlElement> xml;
    if (file.existsAsFile())
    {
        juce::XmlDocument document (file);
        xml = document.getDocumentElement();
    }

    if (xml == nullptr || ! xml->hasTagName ("SETTINGS"))
        xml = std::make_unique<juce::XmlElement> ("SETTINGS");

    xml->setAttribute ("gridRows", juce::jmax (1, rows));
    file.replaceWithText (xml->toString());
}
float loadMouseZoom()
{
    const auto file=gridSettingsFile().getSiblingFile("mouse-zoom.xml");
    if(auto xml=juce::XmlDocument::parse(file))
        return juce::jlimit(0.5f,1.25f,float(xml->getDoubleAttribute("zoom",0.75)));
    return 0.75f;
}
void saveMouseZoom(float zoom)
{
    const auto file=gridSettingsFile().getSiblingFile("mouse-zoom.xml");
    file.getParentDirectory().createDirectory();
    juce::XmlElement xml("LR608Zoom");xml.setAttribute("zoom",double(zoom));
    file.replaceWithText(xml.toString());
}
using ValueEditorShortcut = std::function<bool (const juce::KeyPress&, juce::Component*)>;

juce::String parameterNameWithoutElement (juce::String name)
{
    static constexpr const char* prefixes[] {
        "Kick ", "Snare 1 ", "Snare 2 ", "Snare2 ", "Snare ", "Clap ", "Rim ",
        "Low Tom ", "Mid Tom ", "High Tom ", "LowTom ", "MidTom ", "HighTom ",
        "HiHat ", "Crash ", "Ride ", "Cymbal ", "Maracas ", "Cowbell ",
        "Clave/Cowbell ", "Clave ", "Zap ", "Master "
    };
    for (const auto* prefix : prefixes)
        if (name.startsWithIgnoreCase (prefix))
            return name.substring (static_cast<int> (std::char_traits<char>::length (prefix)));
    return name;
}


juce::String parameterNameWithoutEngineVariant (juce::String name)
{
    // Keep the instrument/family part of the parameter name (Kick, Snare, Tom,
    // etc.) but remove the synthesis-engine qualifier.  This is presentation
    // only: parameter IDs and stored names remain untouched.
    static constexpr const char* prefixes[] {
        "Saike 909 Variant ",
        "Saike Type 0 ", "Saike Type 1 ", "Saike Type 2 ", "Saike Type 3 ",
        "Linn Acoustic ", "Linn ", "Hybrid FM ",
        "808 Circuit ", "909 Crunch ", "Roland 808 909 ",
        "Acoustic ", "Simmons ", "808 ", "909 ",
        "LR-608 ", "Ring Alloy ", "Noise PM ", "Modal Shell ",
        "Clocked Alarm ", "Particle Beacon ", "Modal UFO ",
        "Karplus Wire Tune - ", "Karplus Wire ", "FM Siren ",
        "Grain Laser ", "Chaos Relay ", "Hyper Spring ", "Bouncing Coin ",
        "Physical ", "Wave Mesh ", "Sample Captured "
    };

    bool stripped = true;
    while (stripped)
    {
        stripped = false;
        for (const auto* prefix : prefixes)
            if (name.startsWithIgnoreCase (prefix))
            {
                name = name.substring (static_cast<int> (std::char_traits<char>::length (prefix)));
                stripped = true;
                break;
            }
    }
    return name;
}

juce::String mappedName (juce::StringRef name,
                         std::initializer_list<std::pair<const char*, const char*>> names)
{
    for (const auto& entry : names)
        if (juce::String (name) == entry.first)
            return entry.second;
    return {};
}

// These are the contextual labels from the original LR-608.lua controller.
// A physical JSFX slider changes meaning with the synthesis engine; the VST
// now exposes that meaning directly to both the visual grid and accessibility.
juce::String contextualParameterName (int engine, juce::String structuralName)
{
    const auto& info = lr608::slotEngines[juce::jlimit (0, lr608::slotEngineCount - 1, engine)];
    const auto sub = info.subEngine;
    const auto commonName = parameterNameWithoutElement (structuralName);

    if (info.family == lr608::SlotFamily::kick)
    {
        const auto suffix = mappedName (structuralName, {
            {"Kick Level","Level"},{"Kick Tune","Minimum Pitch"},{"Kick Decay","Amp Decay"},{"Kick Curve","Amp Curve"},
            {"Kick Punch Amount","Pitch Envelope"},{"Kick Punch Time","Pitch Decay"},{"Kick Curve Pitch","Shift Mix"},{"Kick Curve Pitch Decay","Pitch Curve"},
            {"Kick Click Level","Click Boost"},{"Kick Click Tone","Click Frequency"},{"Kick Click Resonance","Noise Resonance"},
            {"Kick Noise Level","Noise Level"},{"Kick Noise Tone","Noise Tone"},{"Kick Noise Decay","Noise Decay"},
            {"Kick Body Drive","Output Drive"},{"Kick Body Drive Mix","Drive Mix"},{"Kick Body Phase","Body Start Phase"},{"Kick Click Phase","Modulator Start Phase"},
            {"Kick LFO Volume Depth","Body Noise Balance"},{"Kick LFO Pitch Depth","FM Depth"},{"Kick LFO Frequency","FM Ratio"},
            {"Kick LFO Wave","Frequency Shift"},{"Kick LFO Delay","Amp Attack"},{"Kick LFO Smooth","Damping"},{"Kick LFO Wave Shape","Saturation Asymmetry"}
        });
        if (suffix.isEmpty()) return commonName; // compressor controls are common
        if (sub == 7)
        {
            const auto linn=mappedName(structuralName,{{"Kick Level","Level"},{"Kick Tune","Membrane Tune"},{"Kick Punch Amount","Pitch Envelope"},{"Kick Punch Time","Pitch Decay"},{"Kick Decay","Membrane Decay"},{"Kick Curve","Membrane Damping"},{"Kick Curve Pitch","Pitch Curve"},{"Kick Curve Pitch Decay","Pitch Curve Decay"},{"Kick Click Level","Beater Level"},{"Kick Click Tone","Beater Tone"},{"Kick Click Resonance","Beater Character"},{"Kick Noise Level","Shell Air Level"},{"Kick Noise Tone","Shell Air Tone"},{"Kick Noise Decay","Shell Air Decay"},{"Kick Body Drive","Input Drive"},{"Kick Body Drive Mix","Drive Mix"},{"Kick Body Phase","Membrane Start Phase"},{"Kick Click Phase","Beater Start Phase"},{"Kick LFO Volume Depth","LFO Volume Depth"},{"Kick LFO Pitch Depth","LFO Pitch Depth"},{"Kick LFO Frequency","LFO Rate"},{"Kick LFO Wave","LFO Wave"},{"Kick LFO Delay","LFO Delay"},{"Kick LFO Smooth","LFO Smooth"},{"Kick LFO Wave Shape","LFO Shape"}});
            return linn.isNotEmpty()?"Linn Acoustic "+linn:commonName;
        }
        if (sub >= 3) return "Saike Type " + juce::String (sub - 3) + " " + suffix;
        if (sub == 2)
        {
            const auto label = mappedName (structuralName, {
                {"Kick Level","909 Kick Level"},{"Kick Tune","909 Kick Tune"},{"Kick Decay","909 Kick Decay"},{"Kick Curve","909 Kick Compression"},
                {"Kick Punch Amount","909 Kick Tune Depth"},{"Kick Punch Time","909 Kick Tune Decay"},{"Kick Curve Pitch","909 Kick Pitch"},{"Kick Curve Pitch Decay","909 Kick Tune Shape"},
                {"Kick Click Level","909 Kick Attack"},{"Kick Click Tone","909 Kick Pulse Tone"},{"Kick Click Resonance","909 Kick Pulse Length"},
                {"Kick Noise Level","909 Kick Noise Level"},{"Kick Noise Tone","909 Kick Noise Tone"},{"Kick Noise Decay","909 Kick Noise Decay"},
                {"Kick Body Drive","909 Kick Distortion"},{"Kick Body Drive Mix","909 Kick Distortion Mix"},{"Kick Body Phase","909 Kick VCO Start Phase"},{"Kick Click Phase","909 Kick Pulse Phase"},
                {"Kick LFO Volume Depth","909 Kick Body Attack"},{"Kick LFO Pitch Depth","909 Kick Accent Pitch"},{"Kick LFO Frequency","909 Kick Body Harmonics"},
                {"Kick LFO Wave","909 Kick VCO Shape"},{"Kick LFO Delay","909 Kick Pulse Width"},{"Kick LFO Smooth","909 Kick Circuit Damping"},{"Kick LFO Wave Shape","909 Kick Diode Curve"}
            });
            return label.isNotEmpty() ? label : commonName;
        }
        const auto simmons = mappedName (structuralName, {
            {"Kick Tune","Tone"},{"Kick Curve","Envelope Shape"},{"Kick Punch Amount","Bend"},{"Kick Punch Time","Bend Time"},
            {"Kick Curve Pitch","Second Bend"},{"Kick Curve Pitch Decay","Bend Shape"},{"Kick Click Resonance","Click Length"},
            {"Kick Noise Decay","Noise Tail"},{"Kick Body Drive","Analog Drive"},{"Kick LFO Volume Depth","Noise Movement"},
            {"Kick LFO Pitch Depth","VCO Mod Depth"},{"Kick LFO Frequency","VCO Mod Rate"},{"Kick LFO Wave","VCO Mod Wave"},
            {"Kick LFO Delay","VCO Mod Delay"},{"Kick LFO Smooth","VCO Mod Smooth"},{"Kick LFO Wave Shape","VCO Mod Shape"}
        });
        return juce::String (sub == 0 ? "808 Kick " : "Simmons Kick ")
             + (sub == 1 && simmons.isNotEmpty() ? simmons : commonName);
    }

    if (info.family == lr608::SlotFamily::snare1 || info.family == lr608::SlotFamily::snare2)
    {
        const auto suffix = mappedName (structuralName, {
            {"Snare Level","Level"},{"Snare Click Level","Transient"},{"Snare Body Decay","Pitch Decay"},{"Snare Body Tune","Minimum Pitch"},{"Snare Body Amp Decay","Body Amp Decay"},
            {"Snare Body Level","Body Level"},{"Snare Body Pitch Decay","Pitch Envelope"},{"Snare Body Mid","Amplitude Decay"},{"Snare Body High","Body Brightness"},
            {"Snare Noise Level","Noise Level"},{"Snare Noise Decay","Noise Decay"},{"Snare Noise Tone","Noise Tone"},{"Snare Noise Resonance","Noise Resonance"},
            {"Snare Noise Tone Env","Shared Filter Tone"},{"Snare Noise Attack","Noise Attack"},{"Snare Noise Color","Body Noise Balance"},{"Snare Noise Degrade","Noise Retrigger"},
            {"Snare Filter Env Amount","Body Noise Coupling"},{"Snare Drive","Drive"},{"Snare Drive Mix","Drive Mix"},{"Snare Noise Ring Freq","Frequency Shift"},
            {"Snare Noise Ring Depth","Frequency Shift Mix"},{"Snare Noise Ring Wave","Variation"},{"Snare Noise Ring Smooth","Start Smoothing"},
            {"Snare Noise Ring Delay","Amplitude Attack"},{"Snare Noise Ring Wave Shape","Wave Asymmetry"},{"Snare Comp Threshold","Comp Threshold"},
            {"Snare Comp Ratio","Comp Ratio"},{"Snare Comp Gain","Comp Gain"},{"Snare Comp Attack (ms)","Comp Attack"},{"Snare Comp Release (ms)","Comp Release"},{"Snare Comp Mix","Comp Mix"}
        });
        if (sub == 0 || sub == 1)
        {
            const auto simmons = mappedName (structuralName, {
                {"Snare Body Tune","Tone"},{"Snare Body Level","Tone Level"},{"Snare Body Pitch Decay","Bend"},{"Snare Body Mid","Bend Time"},{"Snare Body High","Tone Shape"},
                {"Snare Noise Resonance","Filter Resonance"},{"Snare Noise Tone Env","Filter Sweep"},{"Snare Noise Color","Noise Texture"},{"Snare Noise Degrade","Noise Flour"},
                {"Snare Filter Env Amount","Filter Dynamics"},{"Snare Drive","Analog Drive"},{"Snare Noise Ring Freq","VCO Mod Rate"},{"Snare Noise Ring Depth","VCO Mod Depth"},
                {"Snare Noise Ring Wave","VCO Mod Wave"},{"Snare Noise Ring Smooth","VCO Mod Smooth"},{"Snare Noise Ring Delay","VCO Mod Delay"},{"Snare Noise Ring Wave Shape","VCO Mod Shape"}
            });
            return juce::String (sub == 0 ? "808 Snare " : "Simmons Snare ")
                 + (sub == 1 && simmons.isNotEmpty() ? simmons : commonName);
        }
        if (sub == 2)
        {
            const auto acoustic = mappedName (structuralName, {
                {"Snare Level","Acoustic Snare Level"},{"Snare Click Level","Acoustic Twack"},{"Snare Body Decay","Acoustic Membrane Decay"},
                {"Snare Body Tune","Acoustic Membrane Tune"},{"Snare Body Level","Acoustic Membrane Level"},{"Snare Body Pitch Decay","Acoustic Mode Spread"},
                {"Snare Body Mid","Acoustic Mid Modes"},{"Snare Body High","Acoustic High Modes"},{"Snare Noise Level","Acoustic Wire Level"},
                {"Snare Noise Decay","Acoustic Wire Decay"},{"Snare Noise Tone","Acoustic Wire Tone"},{"Snare Noise Resonance","Acoustic Modal Resonance"},
                {"Snare Noise Tone Env","Acoustic Air Level"},{"Snare Noise Attack","Acoustic Wire Attack"},{"Snare Noise Color","Acoustic Noise Balance"},
                {"Snare Noise Degrade","Acoustic Sparse Noise"},{"Snare Filter Env Amount","Acoustic Membrane Coupling"},{"Snare Drive","Acoustic Extra Drive"},
                {"Snare Drive Mix","Acoustic Extra Drive Mix"},{"Snare Noise Ring Freq","Acoustic Low Wire Frequency"},{"Snare Noise Ring Depth","Acoustic Strike Variation"},
                {"Snare Noise Ring Wave","Acoustic Mode Set"},{"Snare Noise Ring Smooth","Acoustic Modal Damping"},{"Snare Noise Ring Delay","Acoustic Crack Time"},
                {"Snare Noise Ring Wave Shape","Acoustic Mode Balance"}
            });
            return acoustic.isNotEmpty() ? acoustic : commonName;
        }
        if(sub==8)
        {
            const auto linn=mappedName(structuralName,{
                {"Snare Level","Level"},{"Snare Click Level","Click Level"},{"Snare Body Decay","Body Decay"},{"Snare Body Tune","Body Tune"},
                {"Snare Body Level","Membrane Level"},{"Snare Body Pitch Decay","Pitch Envelope Amount"},{"Snare Body Mid","Mid Modes"},{"Snare Body High","High Modes"},
                {"Snare Noise Level","Wire Level"},{"Snare Noise Decay","Wire Decay"},{"Snare Noise Tone","Wire Tone"},{"Snare Noise Resonance","Wire Resonance"},
                {"Snare Noise Tone Env","Late Wire Brightness"},{"Snare Noise Attack","Wire Bloom"},{"Snare Noise Color","Wire Color"},{"Snare Noise Degrade","Digital Playback"},
                {"Snare Filter Env Amount","Body Wire Coupling"},{"Snare Drive","Drive"},{"Snare Drive Mix","Drive Mix"},{"Snare Noise Ring Freq","Noise Ring Frequency"},
                {"Snare Noise Ring Depth","Noise Ring Depth"},{"Snare Noise Ring Wave","Noise Ring Wave"},{"Snare Noise Ring Smooth","Noise Ring Smooth"},{"Snare Noise Ring Delay","Noise Ring Delay"},
                {"Snare Noise Ring Wave Shape","Pitch Decay Time"}
            });
            return "Linn Snare "+(linn.isNotEmpty()?linn:commonName);
        }
        auto selectedSuffix = suffix;
        if (sub == 6)
        {
            const auto hybrid = mappedName (structuralName, {
                {"Snare Body Decay","Body Decay"},{"Snare Body Tune","Body Tune"},{"Snare Body Pitch Decay","FM Amount"},{"Snare Body Mid","Second Oscillator"},
                {"Snare Body High","Oscillator Ratio"},{"Snare Noise Level","Wire Level"},{"Snare Noise Decay","Wire Decay"},{"Snare Noise Tone","Wire Tone"},
                {"Snare Noise Resonance","Wire Resonance"},{"Snare Noise Tone Env","FM Ratio"},{"Snare Noise Attack","Wire Attack"},{"Snare Noise Color","Noise Color"},
                {"Snare Filter Env Amount","FM Envelope"},{"Snare Noise Ring Delay","Attack"},{"Snare Noise Ring Wave Shape","Asymmetry"}
            });
            if (hybrid.isNotEmpty()) selectedSuffix = hybrid;
        }
        const auto prefix = sub == 6 ? "Hybrid FM Snare 1 "
                          : sub == 7 ? "Saike 909 Variant Snare 1 "
                                     : "Saike Type " + juce::String (sub - 2) + " Snare 1 ";
        return prefix + (selectedSuffix.isNotEmpty() ? selectedSuffix : commonName);
    }

    if (info.family == lr608::SlotFamily::clap)
    {
        const auto labels = mappedName (structuralName, {
            {"Clap Level","Level"},{"Clap Decay","Tail"},{"Clap Tone","Tone"},{"Clap Hit Level","Attack"},{"Clap Filter Tone","Tune"},
            {"Clap Resonance","Resonance"},{"Clap Character","Character"},{"Clap Filter Decay Follow","Sweep"},
            {"Clap Sequence Balance","Balance"},{"Clap Body Size","Body"},{"Clap Dirt","Dirt"}
        });
        const auto index = structuralName == "Clap Level" ? 0 : structuralName == "Clap Decay" ? 1 : structuralName == "Clap Tone" ? 2
                         : structuralName == "Clap Hit Level" ? 3 : structuralName == "Clap Filter Tone" ? 4 : structuralName == "Clap Resonance" ? 5
                         : structuralName == "Clap Character" ? 6 : structuralName == "Clap Filter Decay Follow" ? 7 : structuralName == "Clap Sequence Balance" ? 8
                         : structuralName == "Clap Body Size" ? 9 : structuralName == "Clap Dirt" ? 10 : -1;
        static constexpr const char* exact[][11] = {
            {"909 Ensemble Level","909 Ensemble Tail","909 Ensemble Tone","909 Hand Attack","909 Ensemble Tune","909 Ensemble Resonance","909 Hands","909 Ensemble Sweep","909 Dry Tail Balance","909 Hand Spread","909 Logic Noise"},
            {"909 Clap Level","909 Tail Decay","909 Noise Tone","909 Pop Level","909 Filter Tune","909 Filter Resonance","909 Burst Spacing","909 Filter Sweep","909 Burst Tail Balance","909 Clap Body","909 VCA Trash"},
            {"Roland Clap Level","Roland Clap Reverb Decay","Roland Clap Tone","Roland Clap Burst Level","Roland Clap Filter Tune","Roland Clap Resonance","Roland Clap 808 909 Character","Roland Clap Filter Sweep","Roland Clap Burst Reverb Balance","Roland Clap Body","Roland Clap VCA Dirt"}
        };
        if (index >= 0 && sub < 3) return exact[sub][index];
        if(index>=0&&sub==6)return "Linn Clap "+labels;
        return index >= 0 ? "Saike Clap " + labels : commonName;
    }

    if (info.family == lr608::SlotFamily::lowTom || info.family == lr608::SlotFamily::midTom || info.family == lr608::SlotFamily::highTom)
    {
        if (sub >= 2) return "Saike Type " + juce::String (sub - 2) + " " + structuralName;
        auto ending = structuralName;
        if (sub == 1)
        {
            ending = ending.replace (" Tune", " Tone").replace (" Pitch Decay", " Bend Time").replace (" Pitch Amount", " Bend")
                           .replace (" Wave Morph", " Noise Texture").replace (" Saturation", " Analog Drive")
                           .replace (" Noise LPF", " Noise Tone").replace (" Noise Decay", " Noise Tail");
        }
        else ending = ending.replace (" Click Level", " Click");
        return juce::String (sub == 0 ? "808 " : "Simmons ") + ending;
    }

    auto prefixed = [&] (const char* const* prefixes, int count, juce::String semantic)
    {
        return juce::String (prefixes[juce::jlimit (0, count - 1, sub)]) + " " + semantic;
    };
    if (info.family == lr608::SlotFamily::rim)
    {
        static constexpr const char* prefixes[]{"LR-608","Saike Type 0","Saike Type 1","Saike Type 2","Acoustic Cross-Stick","Acoustic Pop Rimshot"};
        auto semantic = mappedName (structuralName, {{"Rim Level","Rim Level"},{"Rim Decay","Rim Decay"},{"Rim Tone","Rim Tune"},{"Rim Click Level","Rim Exciter"},{"Rim Second Mode Level","Rim Body"},{"Rim Second Mode Tune","Rim Mode Spread"}});
        if (sub > 0) semantic = mappedName (structuralName, {{"Rim Level","Gain dB"},{"Rim Decay","Decay"},{"Rim Tone","Tune"},{"Rim Click Level","Pan"},{"Rim Second Mode Level","Second Mode Level"},{"Rim Second Mode Tune","Second Mode Tune"}});
        if(sub==4)semantic=mappedName(structuralName,{{"Rim Level","Gain dB"},{"Rim Decay","Decay"},{"Rim Tone","Stick Tune"},{"Rim Click Level","Stick Character"},{"Rim Second Mode Level","Shell Level"},{"Rim Second Mode Tune","Shell Tune"}});
        if(sub==5)semantic=mappedName(structuralName,{{"Rim Level","Gain dB"},{"Rim Decay","Decay"},{"Rim Tone","Body Tone"},{"Rim Click Level","Crack Character"},{"Rim Second Mode Level","Snare Wire Level"},{"Rim Second Mode Tune","Shell and Wire Tune"}});
        return semantic.isNotEmpty() ? prefixed (prefixes, 6, semantic) : commonName;
    }
    if (info.family == lr608::SlotFamily::hatClosed || info.family == lr608::SlotFamily::hatOpen)
    {
        static constexpr const char* prefixes[]{"LR-608","Ring Alloy","Noise PM","Modal Shell","Saike Type 0","Saike Type 1","Saike Type 2"};
        auto semantic = structuralName == "HiHat Resonance Mod Speed (Hz)" ? "HiHat Resonance Mod Speed" : structuralName;
        return prefixed (prefixes, 7, semantic);
    }
    if (info.family == lr608::SlotFamily::crash || info.family == lr608::SlotFamily::ride)
    {
        static constexpr const char* prefixes[]{"LR-608","Saike Type 0","Saike Type 1","Saike Type 2"};
        auto semantic = structuralName == "Cymbal Brightness" ? "Cymbal Tone" : structuralName == "Ride Pitch Relax" ? "Duty or Relax" : structuralName == "Ride Relax Speed" ? "Attack" : structuralName;
        return prefixed (prefixes, 4, semantic);
    }
    if (info.family == lr608::SlotFamily::maracas)
    {
        static constexpr const char* prefixes[]{"LR-608","Saike Type 0","Saike Type 1","Saike Type 2"};
        auto semantic = mappedName (structuralName, {{"Maracas Level","Level"},{"Maracas Attack","Attack"},{"Maracas Decay","Decay"},{"Maracas Noise Color","Tune or Color"},{"Maracas S&H Rate","Motion Rate"},{"Maracas S&H Amount","Motion Amount"},{"Maracas Bounce","Bounce"},{"Maracas Ghost Softness","Softness"}});
        return prefixed (prefixes, 4, semantic.isNotEmpty() ? semantic : commonName);
    }
    if (info.family == lr608::SlotFamily::cowbell)
    {
        static constexpr const char* prefixes[]{"LR-608","Saike Type 0","Saike Type 1","Saike Type 2","Saike Type 3","Timbales Physical","Timbales Wave Mesh","Timbales Sample Captured"};
        auto semantic = mappedName (structuralName, {{"Clave/Cowbell Level","Level"},{"Clave/Cowbell Decay","Decay"},{"Clave/Cowbell Base Pitch","Tune"},{"Clave/Cowbell Inharmonic Ratio","Inharmonic Ratio"},{"Clave/Cowbell Click Amount","Click Amount"},{"Clave/Cowbell Click Sharpness","Click Sharpness"},{"Clave/Cowbell Metal Body Balance","Metal Body Balance"},{"Clave/Cowbell Ring Mod Amount","Ring Mod Amount"},{"Clave/Cowbell Accent Bite","Accent Bite"},{"Clave/Cowbell Pitch Snap Amount","Pitch Snap Amount"},{"Clave/Cowbell Saturation Mix","Saturation Mix"}});
        if (sub == 5 && structuralName == "Clave/Cowbell Click Amount") semantic = "Pitch Env Amount";
        if (sub == 5 && structuralName == "Clave/Cowbell Click Sharpness") semantic = "Pitch Env Velocity Time";
        if (sub == 7) {
            const auto captured = mappedName (structuralName, {
                {"Clave/Cowbell Level","Level"},{"Clave/Cowbell Decay","Body Decay"},{"Clave/Cowbell Base Pitch","Tune"},
                {"Clave/Cowbell Inharmonic Ratio","Tone"},{"Clave/Cowbell Click Amount","Attack Level"},{"Clave/Cowbell Click Sharpness","Attack Sharpness"},
                {"Clave/Cowbell Metal Body Balance","Metal Level"},{"Clave/Cowbell Ring Mod Amount","Body Level"},{"Clave/Cowbell Accent Bite","Velocity Dynamics"},
                {"Clave/Cowbell Pitch Snap Amount","Velocity Pitch Flex"},{"Clave/Cowbell Saturation Mix","Saturation"}
            });
            return "Timbales Sample Captured " + (captured.isNotEmpty() ? captured : commonName);
        }
        return prefixed (prefixes, 8, semantic.isNotEmpty() ? semantic : commonName);
    }
    if (info.family == lr608::SlotFamily::zap)
    {
        static constexpr const char* prefixes[]{"LR-608","Clocked Alarm","Particle Beacon","Modal UFO","Karplus Wire","FM Siren","Grain Laser","Chaos Relay","Hyper Spring","Bouncing Coin","Karplus Wire Tune -"};
        auto semantic = mappedName (structuralName, {{"Zap Level","Level"},{"Zap Fast Decay","Fast Decay"},{"Zap Slow Decay","Slow Decay"},{"Zap Curve","Curve"},{"Zap Tune","Tune"},{"Zap Click Level","Click Level"},{"ZAP LFO Frequency","LFO Frequency"},{"ZAP LFO Pitch Depth","LFO Pitch Depth"},{"ZAP LFO Wave","LFO Wave"},{"ZAP LFO Smooth","LFO Smooth"},{"ZAP LFO Delay","LFO Delay"},{"ZAP LFO Wave Shape","LFO Wave Shape"},{"Zap Ring Mix","Ring Mix"},{"Zap Ring Frequency","Ring Frequency"},{"Zap Ring Wave","Ring Wave"},{"Zap Ring Env Freq Mod","Ring Envelope"},{"Zap Comp Threshold","Comp Threshold"},{"Zap Comp Ratio","Comp Ratio"},{"Zap Comp Gain","Comp Gain"},{"Zap Comp Attack (ms)","Comp Attack"},{"Zap Comp Release (ms)","Comp Release"},{"Zap Comp Mix","Comp Mix"}});
        return prefixed (prefixes, 11, semantic.isNotEmpty() ? semantic : commonName);
    }
    return commonName;
}

class ShortcutValueTextEditor final : public juce::TextEditor
{
public:
    ShortcutValueTextEditor (const juce::String& name, ValueEditorShortcut callback)
        : juce::TextEditor (name), shortcut (std::move (callback)) {}
    bool keyPressed (const juce::KeyPress& key) override
    {
        // Escape is a host FX-window shortcut, even while the numeric
        // editor in Alt+L has keyboard focus. Do not let TextEditor eat it.
        if (key.getKeyCode() == juce::KeyPress::escapeKey)
            return shortcut && shortcut(key, this);
        if ((key.getModifiers().isAltDown() || key.getModifiers().isCtrlDown() || lr608::shortcuts::isFunctionKey(key.getKeyCode()) || key.getKeyCode() == juce::KeyPress::returnKey || key.getKeyCode() == juce::KeyPress::tabKey)
            && shortcut && shortcut (key, this))
            return true;
        return juce::TextEditor::keyPressed (key);
    }
private:
    ValueEditorShortcut shortcut;
};

class ShortcutSliderLabel final : public juce::Label
{
public:
    explicit ShortcutSliderLabel (ValueEditorShortcut callback) : shortcut (std::move (callback)) {}
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    { return createIgnoredAccessibilityHandler (*this); }
protected:
    juce::TextEditor* createEditorComponent() override
    {
        auto* textEditor = new ShortcutValueTextEditor (getName(), shortcut);
        textEditor->setInputRestrictions (0, "-0123456789.");
        textEditor->applyFontToAllText (getLookAndFeel().getLabelFont (*this));
        return textEditor;
    }
private:
    ValueEditorShortcut shortcut;
};

class ShortcutLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit ShortcutLookAndFeel (ValueEditorShortcut callback,
                                  juce::String popupWindowTitleToUse = {})
        : shortcut (std::move (callback)),
          popupWindowTitle (std::move (popupWindowTitleToUse)) {}
    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* label = new ShortcutSliderLabel (shortcut);
        label->setJustificationType (juce::Justification::centred);
        label->setKeyboardType (juce::TextInputTarget::decimalKeyboard);
        label->setColour (juce::Label::textColourId, slider.findColour (juce::Slider::textBoxTextColourId));
        label->setColour (juce::Label::backgroundColourId, slider.findColour (juce::Slider::textBoxBackgroundColourId));
        label->setColour (juce::Label::outlineColourId, slider.findColour (juce::Slider::textBoxOutlineColourId));
        return label;
    }

    void preparePopupMenuWindow (juce::Component& window) override
    {
        juce::LookAndFeel_V4::preparePopupMenuWindow (window);
        if (popupWindowTitle.isNotEmpty())
        {
            window.setName (popupWindowTitle);
            window.setTitle (popupWindowTitle);
        }
    }

private:
    ValueEditorShortcut shortcut;
    juce::String popupWindowTitle;
};

constexpr int stepWidths[] { 1, 5, 10, 15, 20 };
constexpr int parameterPageStep = 5;
constexpr int valuePageStep = 40;
// Alt+D has four VERTICAL columns (3, 3, 3, 1), not Alt+L's
// user-configurable fixed-height grid.  The order is also the search order.
constexpr const char* slotParameterNames[10] {
    "Slot", "Engine", "Layer", "MIDI Note", "MIDI Choke Trigger",
    "MIDI Choke Target", "Roll Division", "Roll Shuffle",
    "Roll Second Hit Velocity Reduction", "Output"
};

// A restrained hybrid of classic analogue and early-digital drum-machine colours.
// These are deliberately high-contrast: the visual skin must remain as readable as
// the keyboard/screen-reader interface is usable.
const auto background = juce::Colour::fromRGB (0x12, 0x15, 0x18);
const auto panel = juce::Colour::fromRGB (0x1c, 0x21, 0x27);
const auto panelEdge = juce::Colour::fromRGB (0x4a, 0x52, 0x5b);
const auto foreground = juce::Colour::fromRGB (0xf2, 0xea, 0xd9);
const auto mutedText = juce::Colour::fromRGB (0xb0, 0xb7, 0xbe);
const auto orange = juce::Colour::fromRGB (0xe0, 0x8a, 0x3c);
const auto red = juce::Colour::fromRGB (0xc0, 0x5a, 0x52);
const auto cyan = juce::Colour::fromRGB (0x4f, 0xaf, 0xb8);
const auto yellow = juce::Colour::fromRGB (0xd3, 0xae, 0x55);
const auto controlBackground = juce::Colour::fromRGB (0x2a, 0x31, 0x39);
const auto controlBackgroundDark = juce::Colour::fromRGB (0x18, 0x1c, 0x21);
class LR608LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto base = backgroundColour;
        if (shouldDrawButtonAsDown) base = base.brighter (0.12f);
        else if (shouldDrawButtonAsHighlighted) base = base.brighter (0.07f);

        g.setColour (base);
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (button.hasKeyboardFocus(false) ? cyan : base.brighter (button.getToggleState() ? 0.42f : 0.20f).withAlpha (0.75f));
        g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (box.findColour (box.hasKeyboardFocus(true) ? juce::ComboBox::focusedOutlineColourId : juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

        const auto centreX = static_cast<float> (buttonX) + static_cast<float> (buttonW) * 0.5f;
        const auto centreY = static_cast<float> (buttonY) + static_cast<float> (buttonH) * 0.5f;
        juce::Path arrow;
        arrow.addTriangle (centreX - 4.0f, centreY - 2.0f,
                           centreX + 4.0f, centreY - 2.0f,
                           centreX, centreY + 3.5f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (18.0f, static_cast<float> (buttonHeight) * 0.5f),
                                              juce::Font::bold));
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        return juce::Font (juce::FontOptions (juce::jlimit (16.0f, 21.0f,
                                                            static_cast<float> (box.getHeight()) * 0.55f)));
    }
};

const juce::Identifier presetBrowserDirectoryState{"presetBrowserDirectory"};
const juce::Identifier presetBrowserSelectionState{"presetBrowserSelection"};
const juce::Identifier presetBrowserRowState{"presetBrowserRow"};
}

struct LR608AudioProcessorEditor::SlotReportModel final : public juce::ListBoxModel
{
    SlotReportModel(LR608AudioProcessorEditor& editor,bool isFilled):owner(editor),filled(isFilled){}
    int getNumRows() override{return int((filled?owner.slotReportFilledEntries:owner.slotReportEmptyEntries).size());}
    void paintListBoxItem(int row,juce::Graphics&g,int width,int height,bool selected) override
    {
        const auto&entries=filled?owner.slotReportFilledEntries:owner.slotReportEmptyEntries;
        if(!juce::isPositiveAndBelow(row,int(entries.size())))return;
        if(selected)g.fillAll(foreground);g.setColour(selected?background:foreground);g.setFont(juce::FontOptions(15.0f,juce::Font::bold));
        g.drawText(entries[std::size_t(row)].text,8,0,width-16,height,juce::Justification::centredLeft,true);
    }
    juce::String getNameForRow(int row) override
    {
        const auto&entries=filled?owner.slotReportFilledEntries:owner.slotReportEmptyEntries;
        return juce::isPositiveAndBelow(row,int(entries.size()))?entries[std::size_t(row)].text:juce::String();
    }
    void selectedRowsChanged(int row) override
    {
        auto&list=filled?owner.slotReportFilled:owner.slotReportEmpty;
        if(owner.slotReportOpen&&list.hasKeyboardFocus(true))owner.announceSlotReportEntry(filled,row);
    }
    void returnKeyPressed(int row) override{owner.activateSlotReportEntry(filled,row);}
    LR608AudioProcessorEditor& owner;
    bool filled=false;
};

// Matches LSampler-24 TEST187: only real activation/deactivation actions
// count; Show/Hide changes just the visibility of an envelope.
namespace
{
enum class HostEnvelopeCommand { none, show, hide, toggle, activate, deactivate };
HostEnvelopeCommand classifyHostEnvelopeItem(const juce::String& original)
{
    auto label = original.toLowerCase().trim();
    if (label.isEmpty() || label.contains("all envelope") || label.contains("all automation")
        || label.contains("tutte") || label.contains("tutti")
        || label.contains("write") || label.contains("record") || label.contains("learn")
        || label.contains("mode") || label.contains("arm") || label.contains("modulation"))
        return HostEnvelopeCommand::none;
    label = label.replace("&", "").replace("...", "").trim();
    const bool envelope = label.contains("envelope") || label.contains("automation lane")
        || label.contains("automation track") || label.contains("automation for parameter")
        || label.contains("parameter automation") || label.contains("inviluppo")
        || label.contains("corsia di automazione") || label.contains("traccia di automazione")
        || label.contains("pista de automatizaci") || label.contains("courbe d'automation")
        || label.contains("automationsspur");
    if (!envelope) return HostEnvelopeCommand::none;
    if (label.startsWith("disable ") || label.startsWith("deactivate ") || label.startsWith("bypass ")
        || label.startsWith("disattiva ")) return HostEnvelopeCommand::deactivate;
    if (label.startsWith("enable ") || label.startsWith("activate ")
        || label.startsWith("attiva ")) return HostEnvelopeCommand::activate;
    if (label.startsWith("hide ") || label.startsWith("remove ")
        || label.startsWith("nascondi ") || label.startsWith("ocultar ")
        || label.startsWith("masquer ") || label.contains(" ausblenden"))
        return HostEnvelopeCommand::hide;
    if (label.startsWith("show ") || label.startsWith("display ")
        || label.startsWith("mostra ") || label.startsWith("visualizza ")
        || label.startsWith("mostrar ") || label.startsWith("afficher ")
        || label.contains(" anzeigen")) return HostEnvelopeCommand::show;
    if (label.startsWith("toggle ") || label.startsWith("commuta ")
        || label.startsWith("attiva/disattiva ")) return HostEnvelopeCommand::toggle;
    return HostEnvelopeCommand::none;
}
}

juce::AudioProcessorParameter* LR608AudioProcessorEditor::selectedSlotAutomationParameter() const
{
    juce::String id;
    // Slot and Layer are navigation controls; Output currently uses the
    // internal route store and is not exposed as a host automatable parameter.
    switch (selectedSlotColumn)
    {
        case 1: id = lr608::slotEngineId(selectedSlot); break;
        case 3: id = lr608::slotNoteId(selectedSlot); break;
        case 4: id = lr608::slotChokeTriggerId(selectedSlot); break;
        case 5: id = lr608::slotChokeTargetId(selectedSlot); break;
        case 6: id = lr608::slotRollDivisionId(selectedSlot); break;
        case 7: id = lr608::slotRollShuffleId(selectedSlot); break;
        case 8: id = lr608::slotRollReductionId(selectedSlot); break;
        default: return nullptr;
    }
    return processor.parameters.getParameter(id);
}

juce::AudioProcessorParameter* LR608AudioProcessorEditor::selectedGridAutomationParameter() const
{
    const int index = parameterSelector.getSelectedItemIndex();
    if (!juce::isPositiveAndBelow(index, int(visibleCatalogIndices.size()))) return nullptr;
    return processor.parameters.getParameter(
        lr608::generated::parameters[visibleCatalogIndices[std::size_t(index)]].id);
}

int LR608AudioProcessorEditor::getHostAutomationEnvelopeState(juce::AudioProcessorParameter* param) const
{
    if (processor.hasReaperEnvelopeApi())
        return processor.getReaperEnvelopeActive(param);
    if (param == nullptr) return -1;
    auto* host = getHostContext();
    if (host == nullptr) return -1;
    auto context = host->getContextMenuForParameter(param);
    if (context == nullptr) return -1;
    const auto menu = context->getEquivalentPopupMenu();
    juce::PopupMenu::MenuItemIterator iterator(menu, true);
    int matches = 0, state = -1;
    while (iterator.next())
    {
        const auto& item = iterator.getItem();
        if (!item.isEnabled || !item.action || item.isSeparator || item.isSectionHeader)
            continue;
        const auto kind = classifyHostEnvelopeItem(item.text);
        if (kind == HostEnvelopeCommand::none) continue;
        if (++matches > 1) return -1;
        if (kind == HostEnvelopeCommand::deactivate) state = 1;
        else if (kind == HostEnvelopeCommand::activate) state = 0;
        else state = -1;
    }
    return matches == 1 ? state : -1;
}

juce::String LR608AudioProcessorEditor::selectedSlotAutomationLine() const
{
    const std::array<const juce::ComboBox*,10> boxes {&slotSelector,&engineSelector,
        &layerSelector,&noteSelector,&chokeTriggerSelector,&chokeTargetSelector,
        &rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector};
    const int index = juce::jlimit(0,9,selectedSlotColumn);
    auto line = juce::String(slotParameterNames[index]) + ", "
        + (index == 0 ? slotDisplayName(selectedSlot) : boxes[std::size_t(index)]->getText());
    if (observedSlotAutomationState == 1
        && observedSlotAutomationParameter == selectedSlotAutomationParameter())
        line += ", Auto";
    return line;
}

juce::String LR608AudioProcessorEditor::selectedGridAutomationLine() const
{
    const int index = parameterSelector.getSelectedItemIndex();
    if (!juce::isPositiveAndBelow(index,int(visibleNames.size()))) return {};
    auto line = visibleNames[std::size_t(index)];
    if (auto* param = selectedGridAutomationParameter())
        line += ", " + param->getCurrentValueAsText();
    if (observedGridAutomationState == 1
        && observedGridAutomationParameter == selectedGridAutomationParameter())
        line += ", Auto";
    return line;
}

void LR608AudioProcessorEditor::syncSlotAutomationIndicator(bool forceQuery)
{
    auto* param = selectedSlotAutomationParameter();
    const bool changed = observedSlotAutomationParameter != param;
    if (changed || forceQuery)
    {
        const int state = getHostAutomationEnvelopeState(param);
        if (changed || observedSlotAutomationState != state)
        {
            observedSlotAutomationParameter = param;
            observedSlotAutomationState = state;
            updateSlotValueLabel(); // Same ComboBox focus: change the selected item's text only.
        }
    }
}

void LR608AudioProcessorEditor::syncGridAutomationIndicator(bool forceQuery)
{
    auto* param = selectedGridAutomationParameter();
    const bool changed = observedGridAutomationParameter != param;
    if (changed || forceQuery)
    {
        const int state = getHostAutomationEnvelopeState(param);
        if (changed || observedGridAutomationState != state)
        {
            observedGridAutomationParameter = param;
            observedGridAutomationState = state;
            updateParameterLabel();
            if (auto index = parameterSelector.getSelectedItemIndex();
                juce::isPositiveAndBelow(index,int(visibleNames.size())))
                parameterValue.setTitle("Value. " + visibleNames[std::size_t(index)]
                    + (state == 1 ? ", Auto" : ""));
        }
    }
}

bool LR608AudioProcessorEditor::toggleHostAutomationEnvelope(juce::AudioProcessorParameter* param,
                                                               juce::Component* source)
{
    if (param == nullptr) return false;
    const bool slotArea = source == &slotGridSelector || source == &slotValue;
    const auto announceCompact = [this, source, slotArea]()
    {
        if (slotArea) syncSlotAutomationIndicator(true);
        else syncGridAutomationIndicator(true);
        lr608::announceToActiveScreenReader(source != nullptr ? *source : static_cast<juce::Component&>(status),
            slotArea ? selectedSlotAutomationLine() : selectedGridAutomationLine());
    };
    if (processor.hasReaperEnvelopeApi())
    {
        if (processor.toggleReaperEnvelopeActive(param))
        {
            announceCompact();
            return true;
        }
        lr608::announceToActiveScreenReader(source != nullptr ? *source : static_cast<juce::Component&>(status),
            "Automation unavailable for this FX");
        return true; // Do not fall back to Hide, which leaves ACTIVE on.
    }
    auto* host = getHostContext();
    if (host == nullptr) return false;
    auto context = host->getContextMenuForParameter(param);
    if (context == nullptr) return false;
    const auto menu = context->getEquivalentPopupMenu();
    juce::PopupMenu::MenuItemIterator iterator(menu, true);
    std::function<void()> command;
    int matches = 0;
    while (iterator.next())
    {
        const auto& item = iterator.getItem();
        if (!item.isEnabled || !item.action || item.isSeparator || item.isSectionHeader) continue;
        const auto kind = classifyHostEnvelopeItem(item.text);
        if (kind != HostEnvelopeCommand::activate && kind != HostEnvelopeCommand::deactivate) continue;
        if (++matches > 1) break;
        command = item.action;
    }
    if (matches != 1 || !command) return false;
    command(); // Must execute before destruction of the host context menu.
    announceCompact();
    return true;
}

class LR608AudioProcessorEditor::PresetFolderTreeItem final : public juce::TreeViewItem
{
public:
    PresetFolderTreeItem(LR608AudioProcessorEditor& editorToUse, const juce::File& folder)
        : editor(editorToUse), directory(folder)
    {
        for (const auto& entry : editor.processor.presetManager.listDirectory(directory))
            if (entry.isDirectory)
            {
                hasSubFolders = true;
                break;
            }
    }

    bool mightContainSubItems() override { return hasSubFolders; }
    int getItemHeight() const override { return 30; }
    const juce::File& getDirectory() const noexcept { return directory; }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        auto bounds = juce::Rectangle<int> (0, 0, width, height);
        if (isSelected())
        {
            g.setColour (orange.withAlpha (0.22f));
            g.fillRoundedRectangle (bounds.reduced (2, 1).toFloat(), 5.0f);
        }

        auto icon = bounds.removeFromLeft (height).withSizeKeepingCentre (22, 17).toFloat();
        juce::Path folder;
        folder.startNewSubPath (icon.getX() + 2.0f, icon.getY() + 6.0f);
        folder.lineTo (icon.getX() + 8.0f, icon.getY() + 6.0f);
        folder.lineTo (icon.getX() + 10.5f, icon.getY() + 2.5f);
        folder.lineTo (icon.getRight() - 2.0f, icon.getY() + 2.5f);
        folder.lineTo (icon.getRight() - 2.0f, icon.getBottom() - 2.5f);
        folder.lineTo (icon.getX() + 2.0f, icon.getBottom() - 2.5f);
        folder.closeSubPath();
        g.setColour (isSelected() ? orange.brighter (0.15f) : juce::Colour::fromRGB(0xd8,0xb4,0x68));
        g.fillPath (folder);
        g.setColour (background.withAlpha (0.35f));
        g.drawLine (icon.getX() + 2.0f, icon.getY() + 7.5f,
                    icon.getRight() - 2.0f, icon.getY() + 7.5f, 1.0f);

        g.setColour (foreground);
        g.setFont (juce::Font (juce::FontOptions (16.0f, isSelected() ? juce::Font::bold
                                                                     : juce::Font::plain)));
        g.drawFittedText (displayName(), bounds.reduced (4, 0),
                          juce::Justification::centredLeft, 1, 0.78f);
    }

    void itemClicked (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu())
            return;

        editor.navigatePresetFolder (directory);
    }

    void itemOpennessChanged (bool isNowOpen) override
    {
        if (! isNowOpen || childrenCreated)
            return;

        childrenCreated = true;
        for (const auto& entry : editor.processor.presetManager.listDirectory (directory))
            if (entry.isDirectory)
                addSubItem (new PresetFolderTreeItem (editor, entry.file));
    }

private:
    juce::String displayName() const
    {
        return directory == editor.processor.presetManager.getLibraryRoot()
                   ? juce::String ("LR-608 Presets")
                   : directory.getFileName();
    }

    LR608AudioProcessorEditor& editor;
    juce::File directory;
    bool hasSubFolders = false;
    bool childrenCreated = false;
};

LR608AudioProcessorEditor::LR608AudioProcessorEditor (LR608AudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    gridRowsPerColumn = loadGridRowsPreference();
    visualLookAndFeel = std::make_unique<LR608LookAndFeel>();
    visualLookAndFeel->setColour (juce::PopupMenu::backgroundColourId, juce::Colour::fromRGB (0x20, 0x25, 0x2a));
    visualLookAndFeel->setColour (juce::PopupMenu::textColourId, foreground);
    visualLookAndFeel->setColour (juce::PopupMenu::highlightedBackgroundColourId, orange);
    visualLookAndFeel->setColour (juce::PopupMenu::highlightedTextColourId, background);
    setLookAndFeel (visualLookAndFeel.get());
    shortcutLookAndFeel = std::make_unique<ShortcutLookAndFeel> (
        [this] (const juce::KeyPress& key, juce::Component* source) { return keyPressed (key, source); });
    helpMenuLookAndFeel = std::make_unique<ShortcutLookAndFeel> (
        ValueEditorShortcut {}, "Choose Help language");
    designSurface.draw=[this](juce::Graphics& g){paintDesign(g);};
    designSurface.setWantsKeyboardFocus(false);
    designSurface.setMouseClickGrabsKeyboardFocus(false);
    designSurface.setBounds(0,0,1180,764);
    addAndMakeVisible(designSurface);
    requestedUiZoom=loadMouseZoom();
    setResizable (true, true);
    setResizeLimits (590, 382, 1888, 1223);
    setSize (juce::roundToInt(1180*requestedUiZoom),juce::roundToInt(764*requestedUiZoom));
    setFocusContainerType (juce::Component::FocusContainerType::keyboardFocusContainer);
    setWantsKeyboardFocus (true);
    addKeyListener (this);

    title.setText ("LR-608", juce::dontSendNotification);
    title.setFont (juce::FontOptions (27.0f, juce::Font::bold));
    title.setJustificationType (juce::Justification::centredLeft);
    title.setAccessible (false);
    status.setAccessible (true);
    status.setTitle ("Status");
    status.setJustificationType (juce::Justification::centredLeft);

    for (std::size_t index = 0; index < std::size (lr608::generated::pages); ++index)
        pageSelector.addItem (lr608::generated::pages[index].name, static_cast<int> (index + 1));
    pageSelector.setAccessible(false);

    for(int slot=lr608::slotCount-1;slot>=0;--slot)slotSelector.addItem(slotDisplayName(slot),slot+1);
    // Display Off first, followed by the engine catalogue in its natural order.
    // Item IDs remain engineIndex + 1, so presets and saved automation retain
    // exactly the same engine indices.
    engineSelector.addItem(lr608::slotEngines[lr608::offEngineIndex].name,lr608::offEngineIndex+1);
    for(int engine=0;engine<lr608::offEngineIndex;++engine)engineSelector.addItem(lr608::slotEngines[engine].name,engine+1);
    for(int note=0;note<128;++note)noteSelector.addItem(juce::String(note),note+1);
    chokeTriggerSelector.addItem("Off",1);chokeTargetSelector.addItem("Off",1);
    for(int note=0;note<128;++note){chokeTriggerSelector.addItem(juce::String(note),note+2);chokeTargetSelector.addItem(juce::String(note),note+2);}
    const juce::StringArray rollDivisions=juce::StringArray::fromTokens("Off|4|6|8|12|16|24|32|48|64|96|128|192|256|384|512|768","|","");
    for(int i=0;i<rollDivisions.size();++i)rollDivisionSelector.addItem(rollDivisions[i],i+1);
    for(int i=0;i<=100;++i)rollShuffleSelector.addItem(juce::String(i)+" %",i+1);
    for(int i=0;i<=1000;++i)rollReductionSelector.addItem(juce::String(i/10.0,1)+" %",i+1);
    for(int output=lr608::OutputStage::stemCount-1;output>=0;--output)outputSelector.addItem("Stereo "+juce::String(output*2+1)+"/"+juce::String(output*2+2),output+1);
    slotSelector.setTitle("Slot"); engineSelector.setTitle("Engine"); layerSelector.setTitle("Layer"); noteSelector.setTitle("MIDI Note");chokeTriggerSelector.setTitle("MIDI Choke Trigger");chokeTargetSelector.setTitle("MIDI Choke Target");rollDivisionSelector.setTitle("Roll Division");rollShuffleSelector.setTitle("Roll Shuffle");rollReductionSelector.setTitle("Roll Second Hit Velocity Reduction");outputSelector.setTitle("Output");
    // Keep the Slot area concise for screen readers.  Alt+D is announced only
    // when focus enters this area, rather than being repeated on every control.
    slotSelector.setDescription({});
    engineSelector.setDescription({});
    layerSelector.setDescription({});
    noteSelector.setDescription({});
    chokeTriggerSelector.setDescription({});
    chokeTargetSelector.setDescription({});
    rollDivisionSelector.setDescription({});rollShuffleSelector.setDescription({});rollReductionSelector.setDescription({});
    outputSelector.setDescription({});
    // The ten visual ComboBoxes are value representations, not ten separate
    // accessibility focus stops.  One virtual ComboBox owns Alt+D keyboard
    // focus and NVDA's control role, exactly like Alt+L parameterSelector.
    for (auto* box : std::array<juce::ComboBox*,10>{&slotSelector,&engineSelector,&layerSelector,
        &noteSelector,&chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,
        &rollShuffleSelector,&rollReductionSelector,&outputSelector})
    {
        box->setAccessible(false);
        box->setWantsKeyboardFocus(false);
        box->setMouseClickGrabsKeyboardFocus(false);
        box->addMouseListener(this, true);
    }
    // Handle envelope shortcut at the ComboBox itself, before native ComboBox
    // keyboard handling. This keeps the accessibility focus on the same cell.
    slotGridSelector.setShortcutHandler([this](const juce::KeyPress& key, juce::Component* source)
    {
        return keyPressed(key, source);
    });
    slotGridSelector.setTitle("Slot parameter");
    slotGridSelector.setDescription({});
    slotGridSelector.setWantsKeyboardFocus(true);
    // Keep the native accessible grid alive and focusable, but do not paint the redundant row.
    slotGridSelector.setAlpha(0.0f);
    slotGridSelector.setInterceptsMouseClicks(false, false);
    slotGridSelector.setExplicitFocusOrder (1);
    for(int index=0;index<10;++index)
        slotGridSelector.addItem(juce::String(slotParameterNames[index]),index+1);
    slotGridSelector.onChange=[this]
    {
        const int index=slotGridSelector.getSelectedItemIndex();
        if(!juce::isPositiveAndBelow(index,10))return;
        selectedSlotColumn=index;
        saveUiPosition(false);
        syncSlotAutomationIndicator();
    };
    slotSelector.setExplicitFocusOrder(1);engineSelector.setExplicitFocusOrder(2);layerSelector.setExplicitFocusOrder(3);noteSelector.setExplicitFocusOrder(4);chokeTriggerSelector.setExplicitFocusOrder(5);chokeTargetSelector.setExplicitFocusOrder(6);rollDivisionSelector.setExplicitFocusOrder(7);rollShuffleSelector.setExplicitFocusOrder(8);rollReductionSelector.setExplicitFocusOrder(9);outputSelector.setExplicitFocusOrder(10);
    slotSelector.onChange=[this]{if(updatingSlotBar||globalOpen)return;processor.captureSlotFromProxy(selectedSlot);const auto item=parameterSelector.getSelectedItemIndex();if(item>=0){if(slotFxPage)rememberedFxGridIndices[selectedSlot]=item;else{rememberedGridIndices[selectedSlot]=item;processor.setSlotGridPosition(selectedSlot,item);}}selectedSlot=juce::jlimit(0,lr608::slotCount-1,slotSelector.getSelectedId()-1);saveUiPosition(false);syncSlotBar(true);};
    engineSelector.onChange=[this]
    {
        if(updatingSlotBar||globalOpen)return;
        processor.captureSlotFromProxy(selectedSlot);
        const bool wasLayer=processor.isSlotLayerAllocated(selectedSlot);
        const auto engine=engineSelector.getSelectedId()-1;
        processor.setSlotEngine(selectedSlot,engine);
        // Turning an existing layer Off should not silently delete it.
        if(wasLayer&&lr608::isOffEngine(engine))processor.setSlotReservedLayer(selectedSlot,true);
        syncSlotBar(true);
        saveUiPosition(false);
    };
    layerSelector.onChange=[this]
    {
        if(updatingSlotBar||globalOpen)return;
        const auto note=juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotNoteId(selectedSlot))->load());
        auto layers=processor.getLayerSlotsForMidiNote(note);
        if(layers.empty())layers.push_back(selectedSlot); // implicit first Off layer
        const auto index=layerSelector.getSelectedItemIndex();
        if(index==int(layers.size())){addLayerFromSelector();return;}
        if(juce::isPositiveAndBelow(index,int(layers.size()))&&layers[std::size_t(index)]!=selectedSlot)
            slotSelector.setSelectedId(layers[std::size_t(index)]+1,juce::sendNotificationSync);
    };
    noteSelector.onChange=[this]{if(updatingSlotBar||globalOpen)return;const auto note=noteSelector.getSelectedItemIndex();if(!processor.canAssignSlotToMidiNote(selectedSlot,note)){syncSlotBar(false);announce("MIDI Note "+juce::String(note)+" already has 8 layers");return;}if(auto*p=processor.parameters.getParameter(lr608::slotNoteId(selectedSlot))){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(float(note)));p->endChangeGesture();}saveUiPosition(false);};
    chokeTriggerSelector.onChange=[this]{if(updatingSlotBar||globalOpen)return;if(auto*p=processor.parameters.getParameter(lr608::slotChokeTriggerId(selectedSlot))){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(float(chokeTriggerSelector.getSelectedItemIndex())));p->endChangeGesture();}saveUiPosition(false);};
    chokeTargetSelector.onChange=[this]{if(updatingSlotBar||globalOpen)return;if(auto*p=processor.parameters.getParameter(lr608::slotChokeTargetId(selectedSlot))){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(float(chokeTargetSelector.getSelectedItemIndex())));p->endChangeGesture();}saveUiPosition(false);};
    const auto setRoll=[this](const juce::String& id,float value)
    {
        if(auto* p=processor.parameters.getParameter(id))
        {p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();}
        saveUiPosition(false);
    };
    rollDivisionSelector.onChange=[this,setRoll]{if(!updatingSlotBar&&!globalOpen)setRoll(lr608::slotRollDivisionId(selectedSlot),float(rollDivisionSelector.getSelectedItemIndex()));};
    rollShuffleSelector.onChange=[this,setRoll]{if(!updatingSlotBar&&!globalOpen)setRoll(lr608::slotRollShuffleId(selectedSlot),float(rollShuffleSelector.getSelectedItemIndex()));};
    rollReductionSelector.onChange=[this,setRoll]{if(!updatingSlotBar&&!globalOpen)setRoll(lr608::slotRollReductionId(selectedSlot),float(rollReductionSelector.getSelectedItemIndex())/10.0f);};
    outputSelector.onChange=[this]{if(updatingSlotBar||globalOpen)return;processor.setSlotOutput(selectedSlot,outputSelector.getSelectedId()-1);saveUiPosition(false);};

    // Alt+D Value follows Alt+L Value focus/arrow behaviour, but is an
    // ordinary keyboard-focusable button: no popup, slider text editor or
    // numeric-entry box can intercept NVDA/OSARA shortcuts.
    slotValue.setShortcutHandler([this](const juce::KeyPress& key, juce::Component* source)
    {
        return keyPressed(key, source);
    });
    slotValue.setWantsKeyboardFocus(true);
    slotValue.setTitle("Value");
    slotValue.setDescription("Enter returns to the Slot grid; arrows change the current value");
    slotValue.setExplicitFocusOrder (2);
    slotValue.onClick=[this] {
        if (selectedSlotColumn==2 && layerSelector.getText()=="Add Layer")
            addLayerFromSelector();
        focusSlotColumn(selectedSlotColumn);
    };
    parameterSelector.setShortcutHandler([this](const juce::KeyPress& key, juce::Component* source)
    {
        return keyPressed(key, source);
    });
    parameterSelector.setTitle ("Parameter");
    parameterSelector.setExplicitFocusOrder (3);
    parameterSelector.onChange = [this] { selectParameter(); };
    parameterValue.setShortcutHandler([this](const juce::KeyPress& key, juce::Component* source)
    {
        return keyPressed(key, source);
    });
    parameterValue.setLookAndFeel (shortcutLookAndFeel.get());
    parameterValue.setSliderStyle (juce::Slider::LinearHorizontal);
    parameterValue.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 190, 30);
    parameterValue.setWantsKeyboardFocus (true);
    parameterValue.setExplicitFocusOrder (4);
    parameterValue.onValueChange = [this]
    {
        updateParameterLabel();
        // The dashboard owns its own gesture and contextual commit. The
        // second SliderAttachment must not process the same change again.
        if (updatingSlotBar || parameterAttachmentChanging || mouseInteractionActive()) return;
        const auto item = parameterSelector.getSelectedItemIndex();
        if (! juce::isPositiveAndBelow (item, static_cast<int> (visibleCatalogIndices.size())))
            return;
        handleContextualParameterChange (
            lr608::generated::parameters[visibleCatalogIndices[item]].id);
        if(!globalOpen)processor.captureSlotParameter(selectedSlot,lr608::generated::parameters[visibleCatalogIndices[item]].id);
    };
    parameterValue.setTitle ("Value");

    reset.onClick = [this] { resetSelected(); };
    reset.setExplicitFocusOrder (6);
    initialize.onClick = [this] { initializeAll(); };
    initialize.setExplicitFocusOrder (7);
    clearSlots.onClick = [this] { clearAllSlots(); };
    clearSlots.setExplicitFocusOrder (8);
    previousPreset.setDescription ({});
    previousPreset.onClick = [this] { changePreset (-1); };
    previousPreset.setExplicitFocusOrder (9);
    nextPreset.setDescription ({});
    nextPreset.onClick = [this] { changePreset (1); };
    nextPreset.setExplicitFocusOrder (10);
    loadPreset.setExplicitFocusOrder (11);loadPreset.onClick=[this]{togglePresetBrowser();};
    savePreset.setExplicitFocusOrder (12);savePreset.onClick=[this]{showPresetSave();};
    help.setExplicitFocusOrder (13);
    help.onClick = [this] { showHelpLanguageMenu(); };
    designSurface.addChildComponent(shortcutEditor);
    shortcutEditor.setVisible(false);
    shortcutEditor.onSave = [this](const lr608::shortcuts::Settings& proposed) { return applyShortcutSettings(proposed); };
    shortcutEditor.onFile = [this](bool saving, const lr608::shortcuts::Settings& pending) { chooseShortcutFile(saving, pending, true); };
    shortcutEditor.onClose = [this] { closeShortcutEditor(); };
    shortcutEditor.onCaptureChanged = [this] { syncMidiShortcutMode(true); };


    const auto aboutText = juce::String("LR-608\nVersion: ") + lr608Version
        + "\nRelease date: " + lr608ReleaseDate
        + "\nProject: " + lr608ProjectUrl
        + "\nContact: " + lr608ContactEmail
        + "\nFirst stable VST3 release, developed from the original LR-608 REAPER JSFX. "
          "90 playable synthesis engines, 128 independent Slots, up to 8 layers per MIDI note, 128 voices and 32 stereo output pairs. "
          "A unified mouse and keyboard interface combines the contributed visual dashboard with the original screen-reader workflow. "
          "The compact main Tab cycle has only two grids: Slot (Alt+D) and parameters (Alt+L). "
          "File (Alt+Shift+F), Actions (Alt+Shift+A) and Help (Alt+H) provide accessible menus; commands remain available without extra Tab stops. "
          "Enter or Alt+V opens Value; Enter returns to the grid. Alt+E opens numeric editing in Alt+L. Alt+F switches Sound/FX; Alt+G opens Global. "
          "File includes Sound and Layer files, Edit Shortcuts, Save/Load, Disable/Enable, Clear and Reset All Shortcuts, and Zoom. "
          "Actions includes Edit Shortcuts, kit and layer operations, reset of the selected sound to the loaded preset, and Copy Parameter Value. "
          "Alt+Shift+F remains available for shortcut recovery. 52 commands offer independent keyboard/MIDI assignments. "
          "Ctrl+Alt+K toggles Standard / Keyboard for each engine Sound or FX grid and Global (181 theme preferences). Keyboard offers 36 direct keys per block. "
          "Ctrl+Shift+A toggles the selected automatable parameter's REAPER envelope ACTIVE state; NVDA announces Auto when active. "
          "Slot, Layer and Output are internal controls. Sound/FX automation uses the existing selected-Slot host proxy parameters. "
          "Level and Volume controls use a nonlinear response where applicable and remain automatable. "
          "Alt+B opens the preset browser; Backspace returns to the parent up to LR-608. Folder names are labelled Folder; preset names omit extensions. "
          "Alt+S saves a kit. Alt+T auditions the selected Slot. Global includes Output Warmth and Transient Designer; Roll controls are per Slot. "
          "The default visual zoom is 75%, with the user's last setting remembered. Alt+H offers guides in eight languages and About. "
          "Preferences are stored locally, not in kits. Thanks to the contributor of the visual layout and mouse workflow, and to everyone who tested LR-608.";
    aboutInfo.setTitle("About LR-608");
    aboutInfo.setMultiLine(true, true);
    aboutInfo.setReturnKeyStartsNewLine(false);
    aboutInfo.setReadOnly(true);
    aboutInfo.setScrollbarsShown(true);
    aboutInfo.setCaretVisible(true);
    aboutInfo.setPopupMenuEnabled(false);
    aboutInfo.setTabKeyUsedAsCharacter(false);
    aboutInfo.setText(aboutText, false);
    aboutInfo.setDescription(aboutText);
    aboutInfo.setWantsKeyboardFocus(true);
    aboutInfo.setExplicitFocusOrder(1);
    aboutInfo.setKeyHandler([this](const juce::KeyPress& key) { return keyPressed(key, &aboutInfo); });
    aboutInfo.onEscapeKey = [this] { closeAbout(); };
    designSurface.addAndMakeVisible(aboutInfo); aboutInfo.setVisible(false);

    aboutProject.setButtonText(juce::String("Project: ") + lr608ProjectUrl);
    aboutProject.setDescription("LR-608 GitHub project URL. Press Enter to open in the default browser.");
    aboutProject.setWantsKeyboardFocus(true); aboutProject.setExplicitFocusOrder(2);
    aboutProject.onClick = [this] { openProjectPage(); }; aboutProject.addKeyListener(this);
    designSurface.addAndMakeVisible(aboutProject); aboutProject.setVisible(false);

    aboutContact.setButtonText(juce::String("Contact: ") + lr608ContactEmail);
    aboutContact.setDescription("LR-608 contact email. Press Enter to open the default email application.");
    aboutContact.setWantsKeyboardFocus(true); aboutContact.setExplicitFocusOrder(3);
    aboutContact.onClick = [this] { openContactEmail(); }; aboutContact.addKeyListener(this);
    designSurface.addAndMakeVisible(aboutContact); aboutContact.setVisible(false);

    aboutClose.setDescription("Closes About. Shortcut Alt+C");
    aboutClose.setWantsKeyboardFocus(true); aboutClose.setExplicitFocusOrder(4);
    aboutClose.onClick = [this] { closeAbout(); }; aboutClose.addKeyListener(this);
    designSurface.addAndMakeVisible(aboutClose); aboutClose.setVisible(false);

    for (auto* component : std::array<juce::Component*, 24> {
                              &title, &status, &slotSelector, &engineSelector,&layerSelector,&noteSelector,&chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector,&slotGridSelector,&parameterSelector,
                              &parameterValue, &slotValue, &reset, &initialize, &clearSlots, &previousPreset,
                              &nextPreset, &loadPreset,&savePreset,&help })
    {
        component->setColour (juce::Label::textColourId, foreground);
        designSurface.addAndMakeVisible (*component);
        component->addKeyListener (this);
    }

    for (auto* box : std::array<juce::ComboBox*, 12> { &slotSelector, &engineSelector,
                                                       &layerSelector, &noteSelector, &chokeTriggerSelector,
                                                       &chokeTargetSelector, &rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector,
                                                       &parameterSelector, &slotGridSelector })
    {
        box->setColour (juce::ComboBox::backgroundColourId, controlBackground);
        box->setColour (juce::ComboBox::textColourId, foreground);
        box->setColour (juce::ComboBox::outlineColourId, panelEdge);
        box->setColour (juce::ComboBox::arrowColourId, orange);
        box->setColour (juce::ComboBox::focusedOutlineColourId, cyan);
    }

    for (auto* button : std::array<juce::TextButton*, 8> { &reset, &initialize, &clearSlots, &previousPreset,
                                                           &nextPreset, &loadPreset, &savePreset,
                                                           &help })
    {
        button->setColour (juce::TextButton::buttonColourId, controlBackground);
        button->setColour (juce::TextButton::buttonOnColourId, orange);
        button->setColour (juce::TextButton::textColourOffId, foreground);
        button->setColour (juce::TextButton::textColourOnId, background);
    }
    initialize.setColour (juce::TextButton::buttonColourId, red.darker (0.12f));
    clearSlots.setColour (juce::TextButton::buttonColourId, orange.darker (0.48f));
    loadPreset.setColour (juce::TextButton::buttonColourId, cyan.darker (0.58f));
    savePreset.setColour (juce::TextButton::buttonColourId, cyan.darker (0.58f));
    help.setColour (juce::TextButton::buttonColourId, yellow.darker (0.58f));
    // Keep only essential controls in the main window. The commands themselves
    // remain in the shortcut catalog and are dispatched without hidden clicks.
    for (auto* button : std::array<juce::TextButton*,8>{&reset,&initialize,&clearSlots,&previousPreset,&nextPreset,&loadPreset,&savePreset,&help})
    {
        button->setVisible(false);
        button->setAccessible(false);
        button->setWantsKeyboardFocus(false);
    }

    for (auto* button : { &initialize, &clearSlots, &help, &reset })
    {
        button->setMouseClickGrabsKeyboardFocus(false);
        button->setVisible(true);
    }
    reset.setButtonText("Reset parameter");

    parameterValue.setColour (juce::Slider::backgroundColourId, controlBackground);
    parameterValue.setColour (juce::Slider::trackColourId, cyan.darker (0.18f));
    parameterValue.setColour (juce::Slider::thumbColourId, orange);
    parameterValue.setColour (juce::Slider::textBoxTextColourId, foreground);
    parameterValue.setColour (juce::Slider::textBoxBackgroundColourId, controlBackgroundDark);
    parameterValue.setColour (juce::Slider::textBoxOutlineColourId, panelEdge);
    status.setColour (juce::Label::backgroundColourId, controlBackgroundDark);
    status.setColour (juce::Label::textColourId, mutedText);
    status.setFont(juce::FontOptions(12.5f));
    status.setText("Drag a knob | double-click resets | right-click for options",juce::dontSendNotification);

    presetFolderTree.setTitle("Preset folders");
    presetFolderTree.setColour(juce::TreeView::backgroundColourId,background);
    presetFolderTree.setColour(juce::TreeView::linesColourId,panelEdge);
    presetFolderTree.setIndentSize(22);presetFolderTree.setRootItemVisible(true);
    presetFolderTree.setOpenCloseButtonsVisible(true);
    presetFolderTree.setWantsKeyboardFocus(false);presetFolderTree.setMouseClickGrabsKeyboardFocus(false);presetFolderTree.setAccessible(false);
    designSurface.addChildComponent(presetFolderTree);
    presetBrowserPath.setTitle("Preset browser folder");presetBrowserPath.setJustificationType(juce::Justification::centredLeft);
    presetBrowser.onKey=[this](const juce::KeyPress& key){return keyPressed(key,&presetBrowser);};
    presetBrowser.setWantsKeyboardFocus(true);
    presetBrowser.setTitle("Preset browser");presetBrowser.setDescription("Folders and valid LR-608 presets. Selection previews the complete kit. Enter opens or confirms. Delete asks to remove a selected user preset. Backspace goes to the parent folder. Alt C cancels and restores the previous kit.");presetBrowser.setAccessible(true);presetBrowser.setMultipleSelectionEnabled(false);presetBrowser.setRowHeight(32);presetBrowser.setOutlineThickness(1);
    presetBrowserBack.setDescription("Goes to the parent preset folder. Shortcut Backspace");presetBrowserBack.onClick=[this]{goToParentPresetFolder();};
    presetBrowserClose.setDescription("Closes the browser and restores the previous kit. Shortcut Alt C");presetBrowserClose.onClick=[this]{closePresetBrowser();};
    presetDeleteLabel.setTitle("Delete preset confirmation");presetDeleteLabel.setJustificationType(juce::Justification::centred);
    presetDeleteYes.setDescription("Permanently deletes the selected preset. Shortcut Y");presetDeleteYes.onClick=[this]{presetDeleteChoiceYes=true;confirmPresetDelete();};
    presetDeleteNo.setDescription("Cancels preset deletion. Default choice. Shortcut N");presetDeleteNo.onClick=[this]{dismissPresetDeleteConfirmation();};
    presetSaveLabel.setText("Preset name",juce::dontSendNotification);presetSaveLabel.setTitle("Save preset");
    presetSaveName.setTitle("Preset name");presetSaveName.setDescription("Type a name for the complete LR-608 kit");presetSaveName.setReturnKeyStartsNewLine(false);presetSaveName.onReturnKey=[this]{commitPresetSave();};presetSaveName.onEscapeKey=[this]{closePresetSave();};
    presetSaveConfirm.onClick=[this]{commitPresetSave();};presetSaveCancel.setDescription("Closes Save preset without saving");presetSaveCancel.onClick=[this]{closePresetSave();};
    presetOverwriteLabel.setTitle("Overwrite preset confirmation");presetOverwriteLabel.setJustificationType(juce::Justification::centred);
    presetOverwriteYes.setDescription("Overwrites the existing preset");presetOverwriteYes.onClick=[this]{confirmPresetOverwrite();};
    presetOverwriteNo.setDescription("Does not overwrite and returns to the preset name. Default choice");presetOverwriteNo.onClick=[this]{dismissPresetOverwriteConfirmation();};
    presetOverwriteClose.setDescription("Closes Save preset and cancels the save");presetOverwriteClose.onClick=[this]{closePresetSave();};
    for(auto*component:std::array<juce::Component*,15>{&presetBrowserPath,&presetBrowser,&presetBrowserBack,&presetBrowserClose,&presetDeleteLabel,&presetDeleteYes,&presetDeleteNo,&presetSaveLabel,&presetSaveName,&presetSaveConfirm,&presetSaveCancel,&presetOverwriteLabel,&presetOverwriteYes,&presetOverwriteNo,&presetOverwriteClose}){designSurface.addAndMakeVisible(*component);component->addKeyListener(this);component->setVisible(false);}

    slotNameLabel.setText("Slot name",juce::dontSendNotification);slotNameLabel.setTitle("Rename Slot");slotNameLabel.setJustificationType(juce::Justification::centred);
    slotNameEditor.setTitle("Slot name");slotNameEditor.setDescription("Type a name for Slot "+juce::String(selectedSlot+1)+". An empty name removes the identity");slotNameEditor.setReturnKeyStartsNewLine(false);slotNameEditor.setInputRestrictions(48);slotNameEditor.onReturnKey=[this]{commitSlotName();};slotNameEditor.onEscapeKey=[this]{closeSlotNameEditor();};
    slotNameConfirm.setDescription("Saves the Slot name. Shortcut Enter");slotNameConfirm.onClick=[this]{commitSlotName();};slotNameCancel.setDescription("Closes without changing the Slot name. Shortcut Escape");slotNameCancel.onClick=[this]{closeSlotNameEditor();};
    for(auto*component:std::array<juce::Component*,4>{&slotNameLabel,&slotNameEditor,&slotNameConfirm,&slotNameCancel}){designSurface.addAndMakeVisible(*component);component->addKeyListener(this);component->setVisible(false);}

    slotReportFilledModel=std::make_unique<SlotReportModel>(*this,true);slotReportEmptyModel=std::make_unique<SlotReportModel>(*this,false);
    slotReportFilled.setModel(slotReportFilledModel.get());slotReportEmpty.setModel(slotReportEmptyModel.get());
    slotReportSummary.setTitle("Slot report");slotReportSummary.setJustificationType(juce::Justification::centred);
    slotReportFilledLabel.setText("Filled Slots",juce::dontSendNotification);slotReportFilledLabel.setTitle("Filled Slots");slotReportFilledLabel.setJustificationType(juce::Justification::centred);
    slotReportEmptyLabel.setText("Empty Slots",juce::dontSendNotification);slotReportEmptyLabel.setTitle("Empty Slots");slotReportEmptyLabel.setJustificationType(juce::Justification::centred);
    slotReportFilled.setTitle("Filled Slots");slotReportFilled.setDescription("Filled Slots and grouped MIDI Note layers. Enter goes to the first Slot in the selected entry");
    slotReportEmpty.setTitle("Empty Slots");slotReportEmpty.setDescription("Empty Slots. Enter goes to the selected Slot");
    for(auto*list:{&slotReportFilled,&slotReportEmpty}){list->setAccessible(true);list->setMultipleSelectionEnabled(false);list->setRowHeight(34);list->setOutlineThickness(1);}
    slotReportClose.setDescription("Closes the Slot report. Shortcut Escape");slotReportClose.onClick=[this]{closeSlotReport();};
    for(auto*component:std::array<juce::Component*,6>{&slotReportSummary,&slotReportFilledLabel,&slotReportEmptyLabel,&slotReportFilled,&slotReportEmpty,&slotReportClose}){designSurface.addAndMakeVisible(*component);component->addKeyListener(this);component->setVisible(false);}

    for (auto* label : std::array<juce::Label*, 8> { &presetBrowserPath, &presetDeleteLabel,
                                                     &presetSaveLabel, &presetOverwriteLabel,
                                                     &slotNameLabel, &slotReportSummary,
                                                     &slotReportFilledLabel, &slotReportEmptyLabel })
        label->setColour (juce::Label::textColourId, foreground);

    for (auto* editor : std::array<juce::TextEditor*, 2> { &presetSaveName, &slotNameEditor })
    {
        editor->setColour (juce::TextEditor::backgroundColourId, controlBackgroundDark);
        editor->setColour (juce::TextEditor::textColourId, foreground);
        editor->setColour (juce::TextEditor::outlineColourId, panelEdge);
        editor->setColour (juce::TextEditor::focusedOutlineColourId, cyan);
        editor->setColour (juce::TextEditor::highlightColourId, orange.withAlpha (0.72f));
        editor->setColour (juce::TextEditor::highlightedTextColourId, background);
    }

    for (auto* list : std::array<juce::ListBox*, 3> { &presetBrowser, &slotReportFilled, &slotReportEmpty })
    {
        list->setColour (juce::ListBox::backgroundColourId, controlBackgroundDark);
        list->setColour (juce::ListBox::outlineColourId, panelEdge);
    }

    for (auto* button : std::array<juce::TextButton*, 12> {
             &presetBrowserBack, &presetBrowserClose, &presetDeleteYes, &presetDeleteNo,
             &presetSaveConfirm, &presetSaveCancel, &presetOverwriteYes, &presetOverwriteNo,
             &presetOverwriteClose, &slotNameConfirm, &slotNameCancel, &slotReportClose,
             })
    {
        button->setColour (juce::TextButton::buttonColourId, controlBackground);
        button->setColour (juce::TextButton::buttonOnColourId, orange);
        button->setColour (juce::TextButton::textColourOffId, foreground);
        button->setColour (juce::TextButton::textColourOnId, background);
    }

    // Additional mouse-only surface; original accessible controls remain direct children.
    knobGrid = std::make_unique<lr608::ui::KnobGrid>(processor);
    knobGrid->onKnobSelected = [this](int, const juce::String& id)
    {
        selectMouseParameter(id);
    };
    knobGrid->onInteractionEnded = [this] { restoreMouseGridFocus(); };
    knobGrid->onKnobAutomation = [this](const juce::String& id)
    {
        selectMouseParameter(id);
        if (auto* p = processor.parameters.getParameter(id))
            toggleHostAutomationEnvelope(p, &parameterSelector);
    };
    knobGrid->onKnobEdited = [this](const juce::String& id)
    {
        handleContextualParameterChange(id);
        if (!globalOpen) processor.captureSlotParameter(selectedSlot, id);
        updateParameterLabel();
    };
    designSurface.addAndMakeVisible(*knobGrid);
    for (auto* button : { &mouseSound, &mouseFx, &mouseGlobal, &mouseAudition,
                         &mouseRename, &mousePresets, &mouseSave, &mouseActions, &mouseFiles, &mouseResetSound, &zoom50, &zoom75, &zoom100, &zoom125 })
    {
        button->setAccessible(false);
        button->setWantsKeyboardFocus(false);
        button->setMouseClickGrabsKeyboardFocus(false);
        button->setColour(juce::TextButton::buttonColourId, panel);
        button->setColour(juce::TextButton::buttonOnColourId, orange);
        button->setColour(juce::TextButton::textColourOffId, foreground);
        button->setColour(juce::TextButton::textColourOnId, background);
        designSurface.addAndMakeVisible(*button);
    }
    mouseSound.setColour(juce::TextButton::buttonOnColourId, orange);
    mouseFx.setColour(juce::TextButton::buttonOnColourId, cyan);
    mouseGlobal.setColour(juce::TextButton::buttonOnColourId, yellow);
    for (auto* button : { &mouseAudition, &mousePresets, &mouseSave, &mouseFiles })
        button->setColour(juce::TextButton::buttonColourId, cyan.darker(0.58f));
    mouseRename.setColour(juce::TextButton::buttonColourId, controlBackground.brighter(0.08f));
    mouseResetSound.setColour(juce::TextButton::buttonColourId, orange.darker(0.48f));
    for (auto* button : { &zoom50, &zoom75, &zoom100, &zoom125 })
        button->setColour(juce::TextButton::buttonOnColourId, cyan);
    mousePresets.setButtonText("Browser");
    mouseSave.setButtonText("Save Preset");
    mouseFiles.setButtonText("File...");
    mouseResetSound.setButtonText("Reset Sounds");
    mouseActions.setColour(juce::TextButton::buttonColourId, cyan.darker(0.38f));
    mouseSound.onClick = [this] { if (globalOpen) closeGlobal(true); if (slotFxPage) toggleSlotParameterPage(); else requestShortcutFocus(parameterSelector); };
    mouseFx.onClick = [this] { if (globalOpen) closeGlobal(true); if (!slotFxPage) toggleSlotParameterPage(); else requestShortcutFocus(parameterSelector); };
    mouseGlobal.onClick = [this] { if (globalOpen) closeGlobal(true); else openGlobal(); };
    mouseAudition.onClick = [this] { processor.requestSlotAudition(selectedSlot); };
    mouseRename.onClick = [this] { showSlotNameEditor(); };
    mousePresets.onClick = [this] { togglePresetBrowser(); };
    mouseSave.onClick = [this] { showPresetSave(); };
    mouseActions.onClick = [this] { showMouseActions(); };
    mouseFiles.onClick=[this]{showFileMenu();};
    mouseResetSound.onClick=[this]{resetSoundToBaseline();};
    zoom50.onClick=[this]{applyZoom(0.5f);};zoom75.onClick=[this]{applyZoom(0.75f);};
    zoom100.onClick=[this]{applyZoom(1.0f);};zoom125.onClick=[this]{applyZoom(1.25f);};
    overlayShade.draw=[this](juce::Graphics& g)
    {
        g.fillAll(background);
        auto bounds=overlayShade.getLocalBounds().toFloat();
        g.setColour(panel);
        g.fillRoundedRectangle(bounds.reduced(0.5f),9.0f);
        g.setColour(panelEdge);
        g.drawRoundedRectangle(bounds.reduced(0.5f),9.0f,1.0f);
    };
    overlayShade.setWantsKeyboardFocus(false);
    overlayShade.setMouseClickGrabsKeyboardFocus(false);
    designSurface.addChildComponent(overlayShade);
    overlayShade.setVisible(false);
    designSurface.addChildComponent(accessibleMenu);
    accessibleMenu.setVisible(false);
    resized();

    selectedSlot=juce::jlimit(0,lr608::slotCount-1,int(processor.parameters.state.getProperty("uiSelectedSlot",0)));
    selectedSlotColumn=juce::jlimit(0,9,int(processor.parameters.state.getProperty("uiSelectedColumn",0)));
    positionWasInGrid=false;
    for(int slot=0;slot<lr608::slotCount;++slot)rememberedGridIndices[slot]=processor.getSlotGridPosition(slot);
    globalGridIndex=juce::jmax(0,int(processor.parameters.state.getProperty("uiGlobalGrid",0)));
    syncSlotBar(true);
    updateSlotValueLabel();
    refreshShortcutHints();
    lastMidiNavigationEvent=processor.getMidiNavigationEvent();
    midiCycleSlots.fill(-1);
    shortcutSettings.publishMidi(processor.midiCommandRouter);
    syncMidiShortcutMode();
    juce::Desktop::getInstance().addFocusChangeListener(this);
    startTimerHz(30);
}

LR608AudioProcessorEditor::~LR608AudioProcessorEditor()
{
    processor.midiCommandRouter.setMode(0,true);
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    removeKeyListener (this);
    for (auto* box : std::array<juce::ComboBox*,10>{&slotSelector,&engineSelector,&layerSelector,&noteSelector,
        &chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector})
        box->removeMouseListener(this);
    stopTimer();
    cancelPendingUpdate();
    pendingShortcutFocusTarget = nullptr;
    soundFileChooser.reset();
    presetFolderTree.setRootItem(nullptr);presetFolderTreeRoot.reset();
    designSurface.draw=nullptr;
    knobGrid.reset();
    parameterValue.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
    helpMenuLookAndFeel.reset();
    shortcutLookAndFeel.reset();
    visualLookAndFeel.reset();
}

void LR608AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll(background);
}
void LR608AudioProcessorEditor::paintDesign (juce::Graphics& g)
{
    const auto designBounds = designSurface.getLocalBounds();
    g.setGradientFill (juce::ColourGradient (juce::Colour::fromRGB (0x17, 0x1b, 0x20), 0.0f, 0.0f,
                                             background, 0.0f, static_cast<float> (designSurface.getHeight()), false));
    g.fillAll();

    auto outer = designBounds.toFloat().reduced (8.0f);
    g.setColour (juce::Colour::fromRGB (0x1a, 0x1f, 0x25));
    g.fillRoundedRectangle (outer, 10.0f);
    g.setColour (panelEdge.withAlpha (0.8f));
    g.drawRoundedRectangle (outer, 10.0f, 1.2f);

    // Four restrained identity bands: a visual nod to the analogue/digital
    // heritage without copying any single vintage faceplate.
    const auto stripeY = 15.0f;
    const auto stripeX = 26.0f;
    const auto stripeWidth = (designSurface.getWidth() - 52.0f) / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const juce::Colour colours[] { orange, foreground.darker (0.30f), red, cyan };
        g.setColour (colours[i]);
        g.fillRect (stripeX + stripeWidth * i, stripeY, stripeWidth, 3.0f);
    }

    const auto overlayOpen = presetBrowserOpen || presetSaveOpen || presetDeleteConfirmationOpen
                          || presetOverwriteConfirmationOpen || slotNameEditorOpen || slotReportOpen
                          || aboutOpen;
    if (overlayOpen)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (designBounds.toFloat().reduced (26.0f), 9.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (designBounds.toFloat().reduced (26.5f), 9.0f, 1.0f);
        return;
    }

    // The product title already fills the header slot; a second "DRUM MACHINE"
    // caption used to overlap it once the version suffix grew to v5.1.

    if (! globalOpen)
    {
        auto slotPanel = slotSelector.getBounds()
                            .getUnion (rollReductionSelector.getBounds())
                            .getUnion (outputSelector.getBounds())
                            .getUnion (mouseRename.getBounds())
                            .expanded (10, 10);
        slotPanel.setTop (slotSelector.getY() - 22);
        slotPanel.setBottom (mouseRename.getBottom() + 10);
        g.setColour (panel);
        g.fillRoundedRectangle (slotPanel.toFloat(), 7.0f);
        g.setColour (panelEdge.withAlpha (0.9f));
        g.drawRoundedRectangle (slotPanel.toFloat(), 7.0f, 1.0f);

        const char* headings[] { "SLOT", "ENGINE", "LAYER", "MIDI NOTE", "MIDI CHOKE TRIGGER", "MIDI CHOKE TARGET", "ROLL DIVISION", "ROLL SHUFFLE", "ROLL 2nd HIT Velocity.Reduction", "OUTPUT" };
        const juce::Component* controls[] { &slotSelector, &engineSelector, &layerSelector, &noteSelector, &chokeTriggerSelector, &chokeTargetSelector, &rollDivisionSelector, &rollShuffleSelector, &rollReductionSelector, &outputSelector };
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.setColour (juce::Colour::fromRGB(255, 190, 65));
        for (int i = 0; i < 10; ++i)
            g.drawFittedText (headings[i], controls[i]->getX() + 4, controls[i]->getY() - 17,
                        controls[i]->getWidth() - 8, 16, juce::Justification::centredLeft, 1);
    }

    if (knobGrid != nullptr && knobGrid->isVisible())
    {
        auto gridPanel = knobGrid->getBounds().expanded (6).toFloat();
        g.setColour (juce::Colour::fromRGB (0x18, 0x1c, 0x22));
        g.fillRoundedRectangle (gridPanel, 9.0f);
        g.setColour (panelEdge.withAlpha (0.5f));
        g.drawRoundedRectangle (gridPanel, 9.0f, 1.0f);

        const auto infoRight = globalOpen ? mouseActions.getX() - 12 : slotValue.getX() - 12;
        auto infoRow = juce::Rectangle<int>(mouseGlobal.getRight() + 14, mouseGlobal.getY(),
            juce::jmax(0, infoRight - mouseGlobal.getRight() - 14), mouseGlobal.getHeight());
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.setColour(globalOpen ? yellow : (slotFxPage ? cyan : orange));
        const auto page = pageSelector.getSelectedItemIndex();
        const auto section = globalOpen ? juce::String("GLOBAL") : (slotFxPage ? juce::String("FX") :
            (juce::isPositiveAndBelow(page, static_cast<int>(std::size(lr608::generated::pages)))
                ? juce::String(lr608::generated::pages[page].name).toUpperCase() : juce::String("SOUND")));
        g.drawText(section + "  |  " + juce::String(static_cast<int>(visibleCatalogIndices.size())) + " parameters",
                   infoRow, juce::Justification::centredLeft, true);

    }
}

void LR608AudioProcessorEditor::resized()
{
    const auto scale=juce::jlimit(0.5f,1.6f,juce::jmin(getWidth()/1180.0f,getHeight()/764.0f));
    const auto x=(getWidth()-1180*scale)*0.5f,y=(getHeight()-764*scale)*0.5f;
    designSurface.setTransform(juce::AffineTransform(scale,0,x,0,scale,y));
    refreshZoomButtons(scale);
    auto area = designSurface.getLocalBounds().reduced(22);
    area.removeFromTop(4);
    auto header = area.removeFromTop(44);
    title.setBounds(header.removeFromLeft(210));
    header.removeFromLeft(8);
    initialize.setBounds(header.removeFromLeft(124).reduced(0,5));
    header.removeFromLeft(8);
    clearSlots.setBounds(header.removeFromLeft(132).reduced(0,5));
    help.setBounds(header.removeFromRight(76).reduced(0,5));header.removeFromRight(8);
    mouseSave.setBounds(header.removeFromRight(104).reduced(0,5));header.removeFromRight(8);
    mousePresets.setBounds(header.removeFromRight(100).reduced(0,5));
    auto zoomRow=header.withSizeKeepingCentre(236,30);
    for(auto* button : {&zoom50,&zoom75,&zoom100,&zoom125})
    {button->setBounds(zoomRow.removeFromLeft(56));zoomRow.removeFromLeft(4);}
    if (!globalOpen)
    {
        area.removeFromTop(10);
        auto slotBar = area.removeFromTop(150);
        const int columnWidth=slotBar.getWidth()/4;
        auto col1=slotBar.removeFromLeft(columnWidth),col2=slotBar.removeFromLeft(columnWidth),col3=slotBar.removeFromLeft(columnWidth),col4=slotBar;
        const auto setThree=[](juce::Rectangle<int> bounds,juce::ComboBox& a,juce::ComboBox& b,juce::ComboBox& c)
        { for(auto* box : { &a, &b, &c }) { bounds.removeFromTop(17); box->setBounds(bounds.removeFromTop(30)); bounds.removeFromTop(3); } };
        setThree(col1,slotSelector,engineSelector,layerSelector);
        setThree(col2,noteSelector,chokeTriggerSelector,chokeTargetSelector);
        setThree(col3,rollDivisionSelector,rollShuffleSelector,rollReductionSelector);
        col4.removeFromTop(17); outputSelector.setBounds(col4.removeFromTop(30)); col4.removeFromTop(20);
        mouseAudition.setBounds(col4.removeFromTop(30)); col4.removeFromTop(20);
        mouseRename.setBounds(col4.removeFromTop(30));
        slotGridSelector.setBounds(slotSelector.getBounds());
    }
    area.removeFromTop(8);
    auto modeRow=area.removeFromTop(38);
    for(auto* button : {&mouseSound,&mouseFx,&mouseGlobal})
    {button->setBounds(modeRow.removeFromLeft(96).reduced(0,3));modeRow.removeFromLeft(6);}
    mouseResetSound.setBounds(modeRow.removeFromRight(122).reduced(0,3));modeRow.removeFromRight(6);
    mouseFiles.setBounds(modeRow.removeFromRight(104).reduced(0,3));modeRow.removeFromRight(6);
    mouseActions.setBounds(modeRow.removeFromRight(94).reduced(0,3));
    modeRow.removeFromRight(6);
    if (!globalOpen) slotValue.setBounds(modeRow.removeFromRight(222).reduced(0,3));
    area.removeFromTop(8);
    auto footer=area.removeFromBottom(18);
    status.setBounds(footer);
    area.removeFromBottom(6);
    auto keyboardStrip=area.removeFromBottom(46);
    parameterSelector.setBounds(keyboardStrip.removeFromLeft(keyboardStrip.getWidth()*43/100).reduced(0,4));
    keyboardStrip.removeFromLeft(8);
    reset.setBounds(keyboardStrip.removeFromRight(132).reduced(0,4));keyboardStrip.removeFromRight(8);
    parameterValue.setBounds(keyboardStrip.reduced(0,2));
    area.removeFromBottom(8);
    if(knobGrid!=nullptr)knobGrid->setBounds(area);

    accessibleMenu.setBounds(designSurface.getLocalBounds().withSizeKeepingCentre(680,550));
    overlayShade.setBounds(designSurface.getLocalBounds().reduced(18));
    shortcutEditor.setBounds(designSurface.getLocalBounds().reduced(16));
    auto overlay=designSurface.getLocalBounds().reduced(36);auto browserTop=overlay.removeFromTop(38);presetBrowserBack.setBounds(browserTop.removeFromLeft(160));browserTop.removeFromLeft(8);presetBrowserClose.setBounds(browserTop.removeFromRight(130));browserTop.removeFromRight(8);presetBrowserPath.setBounds(browserTop);overlay.removeFromTop(10);presetFolderTree.setBounds(overlay.removeFromLeft(330));overlay.removeFromLeft(10);presetBrowser.setBounds(overlay);
    auto deleteArea=designSurface.getLocalBounds().withSizeKeepingCentre(560,190);presetDeleteLabel.setBounds(deleteArea.removeFromTop(76));deleteArea.removeFromTop(18);auto deleteButtons=deleteArea.removeFromTop(38);presetDeleteYes.setBounds(deleteButtons.removeFromLeft(180));presetDeleteNo.setBounds(deleteButtons.removeFromRight(180));
    auto saveArea=designSurface.getLocalBounds().withSizeKeepingCentre(520,190);presetSaveLabel.setBounds(saveArea.removeFromTop(36));saveArea.removeFromTop(8);presetSaveName.setBounds(saveArea.removeFromTop(38));saveArea.removeFromTop(20);auto saveButtons=saveArea.removeFromTop(36);presetSaveConfirm.setBounds(saveButtons.removeFromLeft(150));presetSaveCancel.setBounds(saveButtons.removeFromRight(150));
    auto overwriteArea=designSurface.getLocalBounds().withSizeKeepingCentre(560,190);presetOverwriteLabel.setBounds(overwriteArea.removeFromTop(76));overwriteArea.removeFromTop(18);auto overwriteButtons=overwriteArea.removeFromTop(38);presetOverwriteYes.setBounds(overwriteButtons.removeFromLeft(140));overwriteButtons.removeFromLeft(20);presetOverwriteClose.setBounds(overwriteButtons.removeFromRight(140));overwriteButtons.removeFromRight(20);presetOverwriteNo.setBounds(overwriteButtons);
    auto slotNameArea=designSurface.getLocalBounds().withSizeKeepingCentre(520,190);slotNameLabel.setBounds(slotNameArea.removeFromTop(36));slotNameArea.removeFromTop(8);slotNameEditor.setBounds(slotNameArea.removeFromTop(38));slotNameArea.removeFromTop(20);auto slotNameButtons=slotNameArea.removeFromTop(36);slotNameConfirm.setBounds(slotNameButtons.removeFromLeft(150));slotNameCancel.setBounds(slotNameButtons.removeFromRight(150));
    auto aboutArea=designSurface.getLocalBounds().withSizeKeepingCentre(700,430);auto aboutCloseArea=aboutArea.removeFromBottom(42);aboutArea.removeFromBottom(10);auto aboutContactArea=aboutArea.removeFromBottom(38);aboutArea.removeFromBottom(8);auto aboutProjectArea=aboutArea.removeFromBottom(38);aboutArea.removeFromBottom(10);aboutInfo.setBounds(aboutArea);aboutProject.setBounds(aboutProjectArea);aboutContact.setBounds(aboutContactArea);aboutClose.setBounds(aboutCloseArea.withSizeKeepingCentre(140,36));
    auto reportArea=designSurface.getLocalBounds().reduced(30);slotReportSummary.setBounds(reportArea.removeFromTop(38));reportArea.removeFromTop(6);auto reportHeadings=reportArea.removeFromTop(34);const auto reportGap=12;const auto reportWidth=(reportHeadings.getWidth()-reportGap)/2;slotReportFilledLabel.setBounds(reportHeadings.removeFromLeft(reportWidth));reportHeadings.removeFromLeft(reportGap);slotReportEmptyLabel.setBounds(reportHeadings);auto reportButtonArea=reportArea.removeFromBottom(38);slotReportClose.setBounds(reportButtonArea.withSizeKeepingCentre(150,38));reportArea.removeFromBottom(8);auto filledArea=reportArea.removeFromLeft(reportWidth);reportArea.removeFromLeft(reportGap);slotReportFilled.setBounds(filledArea);slotReportEmpty.setBounds(reportArea);
}

void LR608AudioProcessorEditor::applyZoom(float zoom)
{
    requestedUiZoom=juce::jlimit(0.5f,1.25f,zoom);
    saveMouseZoom(requestedUiZoom);
    setSize(juce::roundToInt(1180*requestedUiZoom),juce::roundToInt(764*requestedUiZoom));
}
void LR608AudioProcessorEditor::refreshZoomButtons(float scale)
{
    const std::pair<juce::TextButton*,float> options[]={{&zoom50,0.5f},{&zoom75,0.75f},{&zoom100,1.0f},{&zoom125,1.25f}};
    for(const auto& option:options)option.first->setToggleState(std::abs(scale-option.second)<0.02f,juce::dontSendNotification);
}
void LR608AudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    if (globalOpen || !slotGridSelector.isEnabled() || event.mods.isPopupMenu()) return;
    const std::array<juce::ComboBox*,10> boxes {&slotSelector,&engineSelector,&layerSelector,
        &noteSelector,&chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,
        &rollShuffleSelector,&rollReductionSelector,&outputSelector};
    auto* origin = event.originalComponent;
    if (origin == nullptr) return;
    for (int i = 0; i < int(boxes.size()); ++i)
    {
        if (origin != boxes[i] && !boxes[i]->isParentOf(origin)) continue;
        selectedSlotColumn = i;
        slotParameterSearch.reset();
        saveUiPosition(false);
        syncSlotAutomationIndicator();
        // ComboBox opens its native popup asynchronously; choose the one
        // accessible Slot grid as its keyboard return target first.
        if (!slotGridSelector.hasKeyboardFocus(true)) slotGridSelector.grabKeyboardFocus();
        break;
    }
}

void LR608AudioProcessorEditor::focusGained (FocusChangeType)
{
    // The editor itself is only a landing point.  Treat this as entering the
    // plug-in from outside so the first real control can announce its area.
    accessibilityFocusArea = 0;
    ++focusAnnouncementSerial;
    scheduleInitialFocusTransfer();
}
void LR608AudioProcessorEditor::announceGridEntry()
{
    const auto serial = ++focusAnnouncementSerial;
    if (!keyboardTheme) return; // Standard never adds a theme announcement.
    juce::Timer::callAfterDelay(70, [safe=juce::Component::SafePointer(this), serial]
    {
        if (safe == nullptr || safe->soundFileDialogOpen || serial != safe->focusAnnouncementSerial || !safe->isShowing()
            || safe->shortcutEditor.isVisible() || safe->aboutOpen || safe->presetBrowserOpen
            || safe->presetSaveOpen || safe->slotNameEditorOpen || safe->slotReportOpen) return;
        if (safe->parameterSelector.hasKeyboardFocus(true) && safe->keyboardTheme)
            safe->announceMidiNavigation("Keyboard");
    });
}
void LR608AudioProcessorEditor::globalFocusChanged(juce::Component* focused)
{
    int newArea=0;
    const bool ownFocus = focused != nullptr && (focused == this || isParentOf(focused));
    if (ownFocus && !shortcutEditor.isVisible() && !aboutOpen && !presetBrowserOpen
        && !presetSaveOpen && !slotNameEditorOpen && !slotReportOpen)
    {
        if (focused == &slotGridSelector) { if (!globalOpen) saveUiPosition(false); newArea=1; }
        else if (focused == &slotValue) { if (!globalOpen) saveUiPosition(false); newArea=3; }
        else if (focused == &parameterSelector || parameterSelector.isParentOf(focused))
        { if (!globalOpen) saveUiPosition(true); newArea=2; }
        else if (focused == &parameterValue || parameterValue.isParentOf(focused))
        { if (!globalOpen) saveUiPosition(true); newArea=3; }
        else newArea=3;
    }
    if (newArea == accessibilityFocusArea) return;
    accessibilityFocusArea = newArea;
    ++focusAnnouncementSerial;
    if (newArea == 2) announceGridEntry();
    // Slot grid: let the native ComboBox report its name, role, value,
    // state and shortcut description in a single focus announcement.
    // A delayed announcement of the shortcut alone interrupts NVDA.
}
juce::Component& LR608AudioProcessorEditor::mainFocusFallback()
{
    return globalOpen ? static_cast<juce::Component&>(parameterSelector) : static_cast<juce::Component&>(slotGridSelector);
}
void LR608AudioProcessorEditor::visibilityChanged() { syncMidiShortcutMode(); if (isVisible()) scheduleInitialFocusTransfer(); }

std::unique_ptr<juce::AccessibilityHandler> LR608AudioProcessorEditor::createAccessibilityHandler()
{
    return createIgnoredAccessibilityHandler (*this);
}

void LR608AudioProcessorEditor::scheduleInitialFocusTransfer()
{
    if (initialFocusTransferPending)
        return;
    initialFocusTransferPending = true;
    juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer (this)]
    {
        if (safe == nullptr)
            return;
        safe->initialFocusTransferPending = false;
        safe->performInitialFocusTransfer();
    });
}

void LR608AudioProcessorEditor::performInitialFocusTransfer()
{
    if (! isShowing() || mouseInteractionActive() || aboutOpen || soundFileDialogOpen || presetBrowserOpen || presetSaveOpen || slotNameEditorOpen || slotReportOpen || shortcutEditor.isVisible())
        return;
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    // Once one of our child controls already owns focus, never force it back
    // to Slot.  The editor container itself is only the host landing point and
    // must NOT count here: when REAPER enters LR-608, focus commonly lands on
    // the editor first and then needs to be transferred to the Slot control.
    if (focused != nullptr && focused != this && isParentOf (focused))
        return;
    auto* peer = getPeer();
    auto* target = static_cast<juce::Component*> (&slotGridSelector);
    auto* handler = target->getAccessibilityHandler();
    const auto nativeAccessibilityReady = handler != nullptr
        && handler->getNativeImplementation() != nullptr;
    // This is the critical LJuno guard: merely selecting LR-608 in an FX Chain
    // must never pull focus away from another plug-in or from the chain itself.
    if (peer == nullptr || ! peer->isFocused() || ! nativeAccessibilityReady)
    {
        if (++initialFocusTransferAttempts < 8)
            scheduleInitialFocusTransfer();
        return;
    }
    initialFocusTransferAttempts = 0;
    target->grabKeyboardFocus();
    if (target->hasKeyboardFocus (false) && handler != nullptr)
        handler->grabFocus();
    if (! target->hasKeyboardFocus (false) && ++initialFocusTransferAttempts < 8)
        scheduleInitialFocusTransfer();
}

void LR608AudioProcessorEditor::requestShortcutFocus (juce::Component& target)
{
    pendingShortcutFocusTarget = &target;
    triggerAsyncUpdate();
}

void LR608AudioProcessorEditor::handleAsyncUpdate()
{
    auto* target = pendingShortcutFocusTarget;
    pendingShortcutFocusTarget = nullptr;
    if (soundFileDialogOpen || mouseInteractionActive() || shortcutEditor.isVisible() || target == nullptr || ! isParentOf (target) || ! target->isShowing() || !target->isEnabled())
        return;
    parameterValue.hideTextBox (false);
    juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
    target->grabKeyboardFocus();
    if (auto* handler = target->getAccessibilityHandler())
        handler->grabFocus();
    if(target->hasKeyboardFocus(true))globalFocusChanged(juce::Component::getCurrentlyFocusedComponent());
}

void LR608AudioProcessorEditor::announce (const juce::String& message)
{
    status.setText (message, juce::dontSendNotification);
    lr608::announceToActiveScreenReader (status, message);
}

void LR608AudioProcessorEditor::announceMidiNavigation (const juce::String& message)
{
    status.setText (message, juce::dontSendNotification);
    lr608::announceToActiveScreenReader (status, message, true);
}

void LR608AudioProcessorEditor::saveUiPosition(bool inGrid)
{
    positionWasInGrid=inGrid;
    processor.parameters.state.setProperty("uiSelectedSlot",selectedSlot,nullptr);
    processor.parameters.state.setProperty("uiSelectedColumn",selectedSlotColumn,nullptr);
    processor.parameters.state.setProperty("uiInGrid",inGrid,nullptr);
    const auto item=parameterSelector.getSelectedItemIndex();
    if(!globalOpen&&item>=0){if(slotFxPage)rememberedFxGridIndices[selectedSlot]=item;else{rememberedGridIndices[selectedSlot]=item;processor.setSlotGridPosition(selectedSlot,item);}}
    if (!inGrid && !globalOpen) updateSlotValueLabel();
}

void LR608AudioProcessorEditor::syncSlotBar(bool updateGrid, bool notifyGrid)
{
    const juce::ScopedValueSetter guard(updatingSlotBar,true);
    const auto engine=juce::jlimit(0,lr608::slotEngineCount-1,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotEngineId(selectedSlot))->load()));
    const auto note=juce::jlimit(0,127,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotNoteId(selectedSlot))->load()));
    const auto chokeTrigger=juce::jlimit(0,128,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotChokeTriggerId(selectedSlot))->load()));
    const auto chokeTarget=juce::jlimit(0,128,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotChokeTargetId(selectedSlot))->load()));
    const auto output=processor.getSlotOutput(selectedSlot);
    slotSelector.setSelectedId(selectedSlot+1,juce::dontSendNotification);
    engineSelector.setSelectedId(engine+1,juce::dontSendNotification);
    layerSelector.clear(juce::dontSendNotification);
    auto layers=processor.getLayerSlotsForMidiNote(note);
    if(layers.empty())layers.push_back(selectedSlot); // implicit first Off layer after Clear
    for(int index=0;index<int(layers.size());++index)
        layerSelector.addItem("Layer "+juce::String(index+1),index+1);
    if(int(layers.size())<lr608::maxMidiNoteLayers)
        layerSelector.addItem("Add Layer",int(layers.size())+1);
    const auto current=std::find(layers.begin(),layers.end(),selectedSlot);
    layerSelector.setSelectedId(current!=layers.end()?int(std::distance(layers.begin(),current))+1:0,
                                juce::dontSendNotification);
    noteSelector.setSelectedItemIndex(note,juce::dontSendNotification);
    chokeTriggerSelector.setSelectedItemIndex(chokeTrigger,juce::dontSendNotification);
    chokeTargetSelector.setSelectedItemIndex(chokeTarget,juce::dontSendNotification);
    rollDivisionSelector.setSelectedItemIndex(juce::jlimit(0,16,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotRollDivisionId(selectedSlot))->load())),juce::dontSendNotification);
    rollShuffleSelector.setSelectedItemIndex(juce::jlimit(0,100,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotRollShuffleId(selectedSlot))->load())),juce::dontSendNotification);
    rollReductionSelector.setSelectedItemIndex(juce::jlimit(0,1000,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotRollReductionId(selectedSlot))->load()*10.0f)),juce::dontSendNotification);
    outputSelector.setSelectedId(output+1,juce::dontSendNotification);
    updateSlotValueLabel();
    syncSlotAutomationIndicator();
    if(updateGrid&&!globalOpen){if(!lr608::isOffEngine(engine)){processor.loadSlotToProxy(selectedSlot);pageSelector.setSelectedItemIndex(lr608::slotEngines[engine].page,juce::dontSendNotification);}updateParameterList();setListIndex(slotFxPage?rememberedFxGridIndices[selectedSlot]:rememberedGridIndices[selectedSlot],notifyGrid);}
}

void LR608AudioProcessorEditor::addLayerFromSelector()
{
    if(globalOpen)return;
    const auto note=juce::jlimit(0,127,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotNoteId(selectedSlot))->load()));
    const auto layers=processor.getLayerSlotsForMidiNote(note);
    if(layers.size()>=std::size_t(lr608::maxMidiNoteLayers))
    {announce("MIDI Note "+juce::String(note)+" already has 8 layers");syncSlotBar(false);return;}
    processor.captureSlotFromProxy(selectedSlot);
    const auto newSlot=processor.addEmptyLayerForMidiNote(note,selectedSlot);
    if(newSlot<0)
    {
        syncSlotBar(false);
        announce("No free Slot available for another Layer");
        return;
    }
    slotSelector.setSelectedId(newSlot+1,juce::sendNotificationSync);
    const auto layerNumber=processor.getActiveSlotLayerNumber(note,newSlot);
    announce("Layer "+juce::String(layerNumber)+" added. Engine Off. MIDI Note "+juce::String(note));
}

void LR608AudioProcessorEditor::focusSlotColumn(int column)
{
    const int next=juce::jlimit(0,9,column);
    const bool changed=next!=selectedSlotColumn;
    selectedSlotColumn=next;
    slotParameterSearch.reset();
    if(changed)
        slotGridSelector.setSelectedItemIndex(next,juce::sendNotificationSync);
    saveUiPosition(false);
    // Moving in Alt+D never clears accessibility focus or focuses a second
    // native ComboBox: NVDA hears the role only once upon entering the grid.
    if(!slotGridSelector.hasKeyboardFocus(false))
        requestShortcutFocus(slotGridSelector);
}

void LR608AudioProcessorEditor::moveInSlotGrid(int rowDelta, int columnDelta)
{
    const int next=lr608::slotUiNavigate(selectedSlotColumn,rowDelta,columnDelta);
    if(next!=selectedSlotColumn)focusSlotColumn(next);
}

void LR608AudioProcessorEditor::refreshSlotGridLabels()
{
    const std::array<const juce::ComboBox*,10> boxes {&slotSelector,&engineSelector,
        &layerSelector,&noteSelector,&chokeTriggerSelector,&chokeTargetSelector,
        &rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector};
    for(int i=0;i<10;++i)
    {
        const auto value=i==0?slotDisplayName(selectedSlot):boxes[std::size_t(i)]->getText();
        auto label=juce::String(slotParameterNames[i]) + ", " + value;
        if (i == selectedSlotColumn && observedSlotAutomationState == 1
            && observedSlotAutomationParameter == selectedSlotAutomationParameter())
            label += ", Auto";
        if(slotGridSelector.getItemText(i)!=label)
            slotGridSelector.changeItemText(i+1,label);
    }
    if(slotGridSelector.getSelectedItemIndex()!=selectedSlotColumn)
        slotGridSelector.setSelectedItemIndex(selectedSlotColumn,juce::dontSendNotification);
}

void LR608AudioProcessorEditor::updateSlotValueLabel()
{
    const std::array<const juce::ComboBox*,10> boxes {
        &slotSelector,&engineSelector,&layerSelector,&noteSelector,
        &chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,
        &rollShuffleSelector,&rollReductionSelector,&outputSelector
    };
    const int index=juce::jlimit(0,9,selectedSlotColumn);
    const auto value=index==0?slotDisplayName(selectedSlot):boxes[std::size_t(index)]->getText();
    refreshSlotGridLabels();
    slotValue.setTitle("Value. " + juce::String(slotParameterNames[index])
        + (observedSlotAutomationState == 1 && observedSlotAutomationParameter == selectedSlotAutomationParameter() ? ", Auto" : ""));
    slotValue.setButtonText("Value: " + value);
    slotValue.setDescription(juce::String(slotParameterNames[index])+", "+value
        + (observedSlotAutomationState == 1 && observedSlotAutomationParameter == selectedSlotAutomationParameter() ? ", Auto" : "")
       +". Up and Down adjust, Page Up and Down adjust faster, Home and End set boundaries. No numeric editor."
       + (shortcutSettings.hint("value").isEmpty() ? juce::String() : juce::String(" ") + shortcutSettings.hint("value")));
}

void LR608AudioProcessorEditor::focusSlotValueAndAnnounce()
{
    if(globalOpen)return;
    updateSlotValueLabel();
    requestShortcutFocus(slotValue);
    announce("Value. " + selectedSlotAutomationLine());
}

bool LR608AudioProcessorEditor::selectNextSlotParameterStartingWith(juce::juce_wchar character,
                                                                     bool backwards)
{
    const auto found=slotParameterSearch.next(static_cast<wchar_t>(character),selectedSlotColumn,
        10,backwards?-1:1,juce::Time::getMillisecondCounter(),
        [](int index) {return std::wstring(juce::String(slotParameterNames[index]).toWideCharPointer());});
    if(found>=0 && found!=selectedSlotColumn)
    {
        selectedSlotColumn=found;
        slotGridSelector.setSelectedItemIndex(found,juce::sendNotificationSync);
        saveUiPosition(false);
    }
    return true; // stop the ComboBox's native one-character search
}

void LR608AudioProcessorEditor::changeSlotBarValue(int direction,bool pageStep,bool boundary,bool maximum)
{
    std::array<juce::ComboBox*,10> boxes {&slotSelector,&engineSelector,&layerSelector,
        &noteSelector,&chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,
        &rollShuffleSelector,&rollReductionSelector,&outputSelector};
    const int column=juce::jlimit(0,9,selectedSlotColumn);
    auto* box=boxes[std::size_t(column)];
    const int count=box->getNumItems();
    if(count<=0)return;
    const int previous=box->getSelectedItemIndex();
    // Slot/Output are displayed in reverse order.  Alt+Up must nevertheless
    // INCREASE the real parameter (same direction as the Alt+L value editor).
    const bool reverseDisplayedOrder=lr608::slotUiReverseValueOrder(column);
    const int indexDirection=reverseDisplayedOrder?-direction:direction;
    int target=previous;
    if(boundary)
        target=(reverseDisplayedOrder? !maximum:maximum)?count-1:0;
    else
        target+=indexDirection*(pageStep?(column>=3&&column<=5?12:column==2?1:5):1);
    target=juce::jlimit(0,count-1,target);
    if(column==3 && target!=previous)
    {
        const int searchDirection=boundary?(target==count-1?-1:1):(indexDirection<0?-1:1);
        target=processor.findAssignableMidiNote(target,searchDirection,selectedSlot);
        if(target<0){announce("No MIDI Note available in this direction. Maximum 8 layers per note");return;}
    }
    if(target==previous)return;
    // Highlight Add Layer without allocating.  Value/Enter explicitly adds it.
    const bool isAddLayer=column==2 && target==count-1 && box->getItemText(target)=="Add Layer";
    box->setSelectedItemIndex(target,isAddLayer?juce::dontSendNotification:juce::sendNotificationSync);
    updateSlotValueLabel();
    announce(juce::String(slotParameterNames[column])+", "+
             (column==0?slotDisplayName(selectedSlot):box->getText()));
}

void LR608AudioProcessorEditor::openGlobal()
{
    if(globalOpen)return;
    auto* focused=juce::Component::getCurrentlyFocusedComponent();
    positionWasInGrid=focused==&parameterSelector||focused==&parameterValue||(focused!=nullptr&&parameterValue.isParentOf(focused));
    positionBeforeGlobalColumn=selectedSlotColumn;positionBeforeGlobalSlot=selectedSlot;
    globalSnapshot.clear();for(const auto*id:{"slider256","outputWarmth","transientAttack","transientSustain","transientSpeed","transientFocus"})globalSnapshot.emplace_back(id,processor.parameters.getRawParameterValue(id)->load());
    globalOpen=true;slotGridSelector.setVisible(false);slotSelector.setVisible(false);engineSelector.setVisible(false);layerSelector.setVisible(false);noteSelector.setVisible(false);chokeTriggerSelector.setVisible(false);chokeTargetSelector.setVisible(false);rollDivisionSelector.setVisible(false);rollShuffleSelector.setVisible(false);rollReductionSelector.setVisible(false);outputSelector.setVisible(false);slotValue.setVisible(false);initialize.setVisible(false);clearSlots.setVisible(false);previousPreset.setVisible(false);nextPreset.setVisible(false);help.setVisible(false);title.setText("Global",juce::dontSendNotification);parameterSelector.setTitle("Global");pageSelector.setSelectedItemIndex(11,juce::dontSendNotification);updateParameterList();setListIndex(globalGridIndex);requestShortcutFocus(parameterSelector);announce(keyboardTheme && parameterSelector.hasKeyboardFocus(true) ? "Global, Keyboard" : "Global");
}

void LR608AudioProcessorEditor::closeGlobal(bool accept)
{
    if(!globalOpen)return;
    if(!accept)for(const auto&entry:globalSnapshot)if(auto*p=processor.parameters.getParameter(entry.first)){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(entry.second));p->endChangeGesture();}
    const auto globalItem=parameterSelector.getSelectedItemIndex();if(globalItem>=0){globalGridIndex=globalItem;processor.parameters.state.setProperty("uiGlobalGrid",globalItem,nullptr);}
    globalOpen=false;title.setText("LR-608",juce::dontSendNotification);parameterSelector.setTitle("Parameter");slotGridSelector.setVisible(true);slotSelector.setVisible(true);engineSelector.setVisible(true);layerSelector.setVisible(true);noteSelector.setVisible(true);chokeTriggerSelector.setVisible(true);chokeTargetSelector.setVisible(true);rollDivisionSelector.setVisible(true);rollShuffleSelector.setVisible(true);rollReductionSelector.setVisible(true);outputSelector.setVisible(true);slotValue.setVisible(true);initialize.setVisible(false);clearSlots.setVisible(false);previousPreset.setVisible(false);nextPreset.setVisible(false);help.setVisible(false);selectedSlot=positionBeforeGlobalSlot;selectedSlotColumn=positionBeforeGlobalColumn;syncSlotBar(true);saveUiPosition(positionWasInGrid);
    if(positionWasInGrid)requestShortcutFocus(parameterSelector);else focusSlotColumn(selectedSlotColumn);
    announce(juce::String(accept?"Global confirmed":"Global cancelled") + (positionWasInGrid && keyboardTheme && parameterSelector.hasKeyboardFocus(true) ? ", Keyboard" : ""));
}

void LR608AudioProcessorEditor::announcePage()
{
    const auto index = pageSelector.getSelectedItemIndex();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (std::size (lr608::generated::pages))))
        return;
    announce (juce::String (lr608::generated::pages[index].name));
}

void LR608AudioProcessorEditor::toggleSlotParameterPage()
{
    if(globalOpen)return;
    const auto engine=juce::jlimit(0,lr608::slotEngineCount-1,engineSelector.getSelectedId()-1);
    if(lr608::isOffEngine(engine)){announce("No parameters. Engine Off");return;}
    const auto item=parameterSelector.getSelectedItemIndex();
    if(item>=0)
    {
        if(slotFxPage)rememberedFxGridIndices[selectedSlot]=item;
        else{rememberedGridIndices[selectedSlot]=item;processor.setSlotGridPosition(selectedSlot,item);}
    }
    slotFxPage=!slotFxPage;
    updateParameterList();
    setListIndex(slotFxPage?rememberedFxGridIndices[selectedSlot]:rememberedGridIndices[selectedSlot],false);
    requestShortcutFocus(parameterSelector);
    announce(juce::String(slotFxPage?"FX parameters":"Sound parameters") + (keyboardTheme ? ", Keyboard" : ""));
}

int LR608AudioProcessorEditor::currentGridRows() const
{
    return juce::jmax (1, gridRowsPerColumn);
}

void LR608AudioProcessorEditor::adjustGridRows (int delta)
{
    const auto count = juce::jmax (1, static_cast<int> (visibleCatalogIndices.size()));
    gridRowsPerColumn = juce::jlimit (1, count, gridRowsPerColumn + delta);
    saveGridRowsPreference (gridRowsPerColumn);
    announce ("Grid " + juce::String (gridRowsPerColumn));
}

void LR608AudioProcessorEditor::updateParameterList()
{
    // A different Slot, Sound/FX page or Global context starts a fresh search.
    parameterSearch.reset();
    const juce::ScopedValueSetter<bool> selectionGuard(mouseParameterSelecting, true);
    refreshTheme();
    attachment.reset();
    visibleCatalogIndices.clear();
    visibleNames.clear();
    parameterSelector.clear (juce::dontSendNotification);
    parameterSelector.setTitle(globalOpen?"Global":(slotFxPage?"FX":"Sound"));
    parameterSelector.setDescription({});
    const auto selectedEngine=juce::jlimit(0,lr608::slotEngineCount-1,engineSelector.getSelectedId()-1);
    if(!globalOpen&&lr608::isOffEngine(selectedEngine))
    {
        parameterSelector.setDescription({});
        parameterValue.setEnabled(false);reset.setEnabled(false);
        refreshMouseGrid();
        return;
    }
    parameterValue.setEnabled(true);reset.setEnabled(true);
    const auto pageIndex = pageSelector.getSelectedItemIndex();
    if (pageIndex < 0) { refreshMouseGrid(); return; }
    const auto& page = lr608::generated::pages[pageIndex];
    const auto family=!globalOpen?lr608::slotEngines[selectedEngine].family:lr608::SlotFamily::kick;
    const auto tomFamily=family==lr608::SlotFamily::lowTom||family==lr608::SlotFamily::midTom||family==lr608::SlotFamily::highTom;
    if(!globalOpen&&slotFxPage&&!tomFamily)
    {
        const auto catalog=lr608::slotPanParameterIndex;
        visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back("Pan");
        auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter("slotPan"))label+=", "+parameter->getCurrentValueAsText();
        parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
    }
    if(!globalOpen&&slotFxPage&&tomFamily)
    {
        const auto catalog=family==lr608::SlotFamily::lowTom?39:family==lr608::SlotFamily::midTom?47:55;
        visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back("Pan");
        auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter(lr608::generated::parameters[catalog].id))label+=", "+parameter->getCurrentValueAsText();
        parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
    }
    if(!globalOpen&&slotFxPage)
    {
        const auto catalog=lr608::slotPingPongPanDepthParameterIndex;
        visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back("Ping Pong Pan Depth");
        auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter("slotPingPongPanDepth"))label+=", "+parameter->getCurrentValueAsText();
        parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
    }
    if(!globalOpen&&slotFxPage)
    {
        for(const auto catalog:{lr608::slotLfoWaveParameterIndex,lr608::slotLfoOneShotParameterIndex,lr608::slotLfoOneShotPercentParameterIndex,
                                lr608::slotLfoPhaseParameterIndex,lr608::slotLfoRateParameterIndex,lr608::slotLfoEnvRateParameterIndex,
                                lr608::slotLfoDelayParameterIndex,lr608::slotLfoSmoothParameterIndex,lr608::slotLfoSquarePwmParameterIndex,
                                lr608::slotLfoUpperSquashParameterIndex,lr608::slotLfoLowerSquashParameterIndex,
                                lr608::slotLfoVolumeDepthParameterIndex,lr608::slotLfoLowPassDepthParameterIndex,
                                lr608::slotLfoHighPassDepthParameterIndex,lr608::slotLfoPanDepthParameterIndex})
        {
            visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back(lr608::generated::parameters[catalog].name);
            auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter(lr608::generated::parameters[catalog].id))label+=", "+parameter->getCurrentValueAsText();
            parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
        }
    }
    if(!globalOpen&&slotFxPage)
    {
        const auto catalog=lr608::slotVoiceOverlapParameterIndex;
        visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back("Voice Overlap");
        auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter("slotVoiceOverlap"))label+=", "+parameter->getCurrentValueAsText();
        parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
    }
    if(!globalOpen&&slotFxPage)
    {
        for(const auto catalog:{lr608::slotLowPassCutoffParameterIndex,lr608::slotLowPassResonanceParameterIndex,lr608::slotHighPassCutoffParameterIndex,lr608::slotHighPassResonanceParameterIndex,
                                lr608::slotFilterEnvelopeAttackParameterIndex,lr608::slotFilterEnvelopeDecayParameterIndex,
                                lr608::slotEnvVolumeDepthParameterIndex,lr608::slotEnvLowPassDepthParameterIndex,
                                lr608::slotEnvHighPassDepthParameterIndex,lr608::slotEnvPanDepthParameterIndex})
        {
            visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back(lr608::generated::parameters[catalog].name);
            auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter(lr608::generated::parameters[catalog].id))label+=", "+parameter->getCurrentValueAsText();
            parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
        }
    }
    if(!globalOpen&&slotFxPage)
    {
        for(const auto catalog:{lr608::slotDelayWetParameterIndex,lr608::slotDelayDivisionParameterIndex,lr608::slotDelayFeedbackParameterIndex,
                                lr608::slotDelayGlideParameterIndex,lr608::slotDelayPitchParameterIndex,lr608::slotDelayFilterParameterIndex,
                                lr608::slotDelayFilterResonanceParameterIndex,lr608::slotDelayLeftOffsetParameterIndex,lr608::slotDelayRightOffsetParameterIndex})
        {
            visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back(lr608::generated::parameters[catalog].name);
            auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter(lr608::generated::parameters[catalog].id))label+=", "+parameter->getCurrentValueAsText();
            parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
        }
    }
    if(!globalOpen&&slotFxPage)
    {
        for(const auto catalog:{lr608::slotDegradeAmountParameterIndex,lr608::slotDegradeBitsParameterIndex,
                                lr608::slotDegradeHoldParameterIndex,lr608::slotDegradeJitterParameterIndex})
        {
            visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back(lr608::generated::parameters[catalog].name);
            auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter(lr608::generated::parameters[catalog].id))label+=", "+parameter->getCurrentValueAsText();
            parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
        }
    }
    if(!globalOpen&&slotFxPage)
    {
        for(const auto catalog:{249,250,251})
        {
            visibleCatalogIndices.push_back(catalog);visibleNames.emplace_back(lr608::generated::parameters[catalog].name);
            auto label=visibleNames.back();if(auto*parameter=processor.parameters.getParameter(lr608::generated::parameters[catalog].id))label+=", "+parameter->getCurrentValueAsText();
            parameterSelector.addItem(label,static_cast<int>(visibleCatalogIndices.size()));
        }
    }
    if(globalOpen||!slotFxPage)
    for (std::size_t item = 0; item < page.parameterCount; ++item)
    {
        for (int catalog = 0; catalog < static_cast<int> (std::size (lr608::generated::parameters)); ++catalog)
        {
            const auto& descriptor = lr608::generated::parameters[catalog];
            if (juce::String (descriptor.id) != page.parameterIds[item])
                continue;
            if(globalOpen&&(juce::String(descriptor.id)=="slider250"||juce::String(descriptor.id)=="slider251"))continue;
            if(lr608::isEngineSelectorId(descriptor.id))continue;
            if(!globalOpen && family==lr608::SlotFamily::snare1)
            {
                const auto snareSub=lr608::slotEngines[selectedEngine].subEngine;
                const auto targetSaike=snareSub==4||snareSub==7;
                const auto id=juce::String(descriptor.id);
                if(targetSaike && (id=="snare1BodyMidTune"||id=="snare1BodyHighTune"||id=="snare1BodyMidDecay"||id=="snare1BodyHighDecay"))continue;
                if(id=="snare1SaikeBodyAmpDecay"&&!targetSaike)continue;
            }
            if(!globalOpen && family==lr608::SlotFamily::cowbell) {
                const auto isCapturedParam=juce::String(descriptor.id).startsWith("capturedTimbale");
                const auto capturedEngine=lr608::slotEngines[selectedEngine].subEngine==7;
                if(capturedEngine && !isCapturedParam)continue;
                if(!capturedEngine && isCapturedParam)continue;
            }
            if(!globalOpen&&catalog==lr608::slotEngines[selectedEngine].routeParameterIndex)continue;
            const auto structuralName=juce::String(page.parameterNames[item]);
            if(pageIndex==5)
            {
                const auto low=structuralName.startsWith("Low Tom")||structuralName.startsWith("LowTom");
                const auto mid=structuralName.startsWith("Mid Tom")||structuralName.startsWith("MidTom");
                const auto high=structuralName.startsWith("High Tom")||structuralName.startsWith("HighTom");
                if((family==lr608::SlotFamily::lowTom&&!low)||(family==lr608::SlotFamily::midTom&&!mid)||(family==lr608::SlotFamily::highTom&&!high))continue;
                // Wave Morph belongs to the 808 tom circuit.  The legacy JSFX
                // reused the physical slider for Simmons because of the 256-slider
                // limit, but the Simmons DSP never reads it.  Do not expose a
                // misleading "Noise Texture" control for the three Simmons toms.
                if(lr608::slotEngines[selectedEngine].subEngine==1&&structuralName.endsWith(" Wave Morph"))continue;
                if(!slotFxPage&&structuralName.endsWith(" Pan"))continue;
            }
            if(pageIndex==7)
            {
                const auto crash=structuralName.startsWith("Crash "),ride=structuralName.startsWith("Ride "),common=structuralName.startsWith("Cymbal ");
                if((family==lr608::SlotFamily::crash&&!(crash||common))||(family==lr608::SlotFamily::ride&&!(ride||common)))continue;
            }
            visibleCatalogIndices.push_back (catalog);
            auto spokenName = globalOpen
                            ? parameterNameWithoutElement (juce::String (page.parameterNames[item]))
                            : parameterNameWithoutElement (parameterNameWithoutEngineVariant (contextualParameterName (selectedEngine, juce::String (page.parameterNames[item]))));
            visibleNames.emplace_back (spokenName);
            auto label = visibleNames.back();
            if (auto* parameter = processor.parameters.getParameter (descriptor.id))
                label += ", " + parameter->getCurrentValueAsText();
            parameterSelector.addItem (label, static_cast<int> (visibleCatalogIndices.size()));
            break;
        }
    }
    parameterSelector.setSelectedItemIndex (0, juce::dontSendNotification);
    selectParameter();
    refreshMouseGrid();
}

void LR608AudioProcessorEditor::refreshMouseGrid()
{
    if (knobGrid == nullptr) return;
    std::vector<lr608::ui::KnobEntry> entries;
    juce::StringArray used;
    juce::String previousGroup;
    int section = 0;
    auto addId = [&](const juce::String& id, const juce::String& label, const juce::String& group)
    {
        if (used.contains(id)) return;
        for (std::size_t i = 0; i < visibleCatalogIndices.size(); ++i)
        {
            if (id != lr608::generated::parameters[visibleCatalogIndices[i]].id) continue;
            lr608::ui::KnobEntry entry;
            entry.id = id;
            entry.name = visibleNames[i];
            // Use the original contextual name whenever an engine reuses a physical parameter
            // for a different purpose (e.g. Kick Tune -> Minimum Pitch).
            entry.label = label.isEmpty() ? entry.name : label;
            if (group != previousGroup || entries.empty())
            {
                ++section;
                entry.sectionName = group;
                previousGroup = group;
            }
            entry.section = section;
            entries.push_back(std::move(entry));
            used.add(id);
            break;
        }
    };
    auto addCatalog = [&](int c, const juce::String& label, const juce::String& group)
    {
        if (juce::isPositiveAndBelow(c, static_cast<int>(std::size(lr608::generated::parameters))))
            addId(lr608::generated::parameters[c].id, label, group);
    };
    if (!globalOpen && slotFxPage)
    {
        addCatalog(lr608::slotLowPassCutoffParameterIndex, "LP Cutoff", "Filter");
        addCatalog(lr608::slotLowPassResonanceParameterIndex, "LP Reso", "Filter");
        addCatalog(lr608::slotHighPassCutoffParameterIndex, "HP Cutoff", "Filter");
        addCatalog(lr608::slotHighPassResonanceParameterIndex, "HP Reso", "Filter");
        addCatalog(lr608::slotFilterEnvelopeAttackParameterIndex, "Attack", "Envelope");
        addCatalog(lr608::slotFilterEnvelopeDecayParameterIndex, "Decay", "Envelope");
        addCatalog(lr608::slotEnvVolumeDepthParameterIndex, "Volume Depth", "Envelope");
        addCatalog(lr608::slotEnvLowPassDepthParameterIndex, "LP Depth", "Envelope");
        addCatalog(lr608::slotEnvHighPassDepthParameterIndex, "HP Depth", "Envelope");
        addCatalog(lr608::slotEnvPanDepthParameterIndex, "Pan Depth", "Envelope");
        addCatalog(lr608::slotLfoWaveParameterIndex, "Wave", "LFO");
        addCatalog(lr608::slotLfoRateParameterIndex, "Frequency", "LFO");
        addCatalog(lr608::slotLfoPhaseParameterIndex, "Phase", "LFO");
        addCatalog(lr608::slotLfoSmoothParameterIndex, "Smooth", "LFO");
        addCatalog(lr608::slotLfoDelayParameterIndex, "Delay", "LFO");
        addCatalog(lr608::slotLfoOneShotParameterIndex, "One Shot", "LFO");
        addCatalog(lr608::slotLfoOneShotPercentParameterIndex, "One Shot %", "LFO");
        addCatalog(lr608::slotLfoEnvRateParameterIndex, "Env Rate", "LFO");
        addCatalog(lr608::slotLfoSquarePwmParameterIndex, "Square PWM", "LFO");
        addCatalog(lr608::slotLfoUpperSquashParameterIndex, "Upper Squash", "LFO");
        addCatalog(lr608::slotLfoLowerSquashParameterIndex, "Lower Squash", "LFO");
        addCatalog(lr608::slotLfoVolumeDepthParameterIndex, "Volume Depth", "LFO");
        addCatalog(lr608::slotLfoLowPassDepthParameterIndex, "LP Depth", "LFO");
        addCatalog(lr608::slotLfoHighPassDepthParameterIndex, "HP Depth", "LFO");
        addCatalog(lr608::slotLfoPanDepthParameterIndex, "Pan Depth", "LFO");
        addCatalog(lr608::slotDelayDivisionParameterIndex, "Time", "Delay");
        addCatalog(lr608::slotDelayFeedbackParameterIndex, "Feedback", "Delay");
        addCatalog(lr608::slotDelayWetParameterIndex, "Wet", "Delay");
        addCatalog(lr608::slotDelayFilterParameterIndex, "Filter", "Delay");
        addCatalog(lr608::slotDelayFilterResonanceParameterIndex, "Resonance", "Delay");
        addCatalog(lr608::slotDelayPitchParameterIndex, "Pitch/Repeat", "Delay");
        addCatalog(lr608::slotDelayGlideParameterIndex, "Glide", "Delay");
        addCatalog(lr608::slotDelayLeftOffsetParameterIndex, "Left Offset", "Delay");
        addCatalog(lr608::slotDelayRightOffsetParameterIndex, "Right Offset", "Delay");
        addCatalog(lr608::slotDegradeAmountParameterIndex, "Amount", "Degrade");
        addCatalog(lr608::slotDegradeBitsParameterIndex, "Bits", "Degrade");
        addCatalog(lr608::slotDegradeHoldParameterIndex, "Hold", "Degrade");
        addCatalog(lr608::slotDegradeJitterParameterIndex, "Jitter", "Degrade");
        addCatalog(lr608::slotPanParameterIndex, "Pan", "Voice & Pan");
        for (int c : {39,47,55}) addCatalog(c, "Pan", "Voice & Pan");
        addCatalog(lr608::slotPingPongPanDepthParameterIndex, "Ping Pong", "Voice & Pan");
        addCatalog(lr608::slotVoiceOverlapParameterIndex, "Voice Overlap", "Voice & Pan");
        addCatalog(249, "Accent Threshold", "Performance");
        addCatalog(250, "Accent Character", "Performance");
    }
    else
    {
        const auto page = pageSelector.getSelectedItemIndex();
        if (juce::isPositiveAndBelow(page, static_cast<int>(std::size(lr608::mouseLayout::pages))))
        {
            const auto& layout = lr608::mouseLayout::pages[page];
            for (std::size_t i = 0; i < layout.parameterCount; ++i)
            {
                const auto group = layout.sectionIndex != nullptr ? layout.sectionIndex[i] : 0;
                juce::String label(layout.parameterLabels[i]);
                if (!globalOpen)
                {
                    const auto plain = parameterNameWithoutElement(juce::String(layout.parameterNames[i]));
                    for (std::size_t k = 0; k < visibleCatalogIndices.size(); ++k)
                        if (juce::String(layout.parameterIds[i]) == lr608::generated::parameters[visibleCatalogIndices[k]].id
                            && visibleNames[k] != plain)
                            label = visibleNames[k];
                }
                addId(layout.parameterIds[i], label,
                      group > 0 && static_cast<std::size_t>(group) <= layout.sectionCount ? layout.sectionNames[group-1] : "Parameters");
            }
        }
    }
    // Any newer official parameter missing from the contributed layout is still exposed.
    for (const auto c : visibleCatalogIndices) addCatalog(c, {}, "Additional parameters");
    // Same-context refreshes preserve the cards, scroll position and live
    // attachments. A different Slot/engine/page must invalidate old menus.
    const auto context = globalOpen ? juce::String("global")
        : juce::String(selectedSlot) + ":" + juce::String(engineSelector.getSelectedId())
            + ":" + juce::String(slotFxPage ? 1 : 0);
    if (context != mouseGridContext)
    {
        mouseGridContext = context;
        knobGrid->clearEntries();
    }
    knobGrid->setEntries(std::move(entries), globalOpen ? yellow : (slotFxPage ? cyan : orange));
    const auto item = parameterSelector.getSelectedItemIndex();
    knobGrid->setSelectedParameter(juce::isPositiveAndBelow(item, int(visibleCatalogIndices.size()))
        ? juce::String(lr608::generated::parameters[visibleCatalogIndices[item]].id) : juce::String(), false);
    refreshMouseMode();
}

bool LR608AudioProcessorEditor::mouseInteractionActive() const
{
    return mousePopupOpen || (knobGrid != nullptr && knobGrid->hasActiveInteraction());
}

void LR608AudioProcessorEditor::selectMouseParameter(const juce::String& id)
{
    for (std::size_t i = 0; i < visibleCatalogIndices.size(); ++i)
    {
        if (id != lr608::generated::parameters[visibleCatalogIndices[i]].id) continue;
        const juce::ScopedValueSetter<bool> guard(mouseParameterSelecting, true);
        // Commit an existing accessible Value editor to its old attachment
        // before selecting a different parameter with the mouse.
        if (parameterSelector.getSelectedItemIndex()!=static_cast<int>(i))
            parameterValue.hideTextBox(false);
        setListIndex(static_cast<int>(i), false);
        if (knobGrid != nullptr) knobGrid->setSelectedParameter(id, false);
        // A deliberate mouse click chooses the corresponding accessible grid,
        // not an additional focus stop. Do not re-grab an already focused grid.
        if (!parameterSelector.hasKeyboardFocus(true) && parameterSelector.isShowing()
            && parameterSelector.isEnabled())
            parameterSelector.grabKeyboardFocus();
        break;
    }
}

void LR608AudioProcessorEditor::restoreMouseGridFocus()
{
    if (!isShowing() || mouseInteractionActive() || soundFileDialogOpen || aboutOpen
        || presetBrowserOpen || presetSaveOpen || slotNameEditorOpen || slotReportOpen
        || shortcutEditor.isVisible() || juce::Component::getCurrentlyModalComponent() != nullptr) return;
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    // Do not steal focus from a different control, plugin, or the host.
    if (focused != nullptr && focused != this && focused != &designSurface
        && (knobGrid == nullptr || !knobGrid->isParentOf(focused))) return;
    if (auto* peer = getPeer(); peer != nullptr && peer->isFocused() && parameterSelector.isShowing())
        parameterSelector.grabKeyboardFocus();
}

void LR608AudioProcessorEditor::restoreMenuFocus(juce::Component* target)
{
    if (!isShowing() || target == nullptr || !isParentOf(target) || !target->isShowing() || !target->isEnabled()) return;
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    if (focused != nullptr && focused != this && !isParentOf(focused)) return;
    if (focused != target && (focused==&slotGridSelector || focused==&slotValue
        || focused==&parameterSelector || focused==&parameterValue)) return;
    if (auto* peer = getPeer(); peer != nullptr && peer->isFocused() && !target->hasKeyboardFocus(true))
        target->grabKeyboardFocus();
}

void LR608AudioProcessorEditor::refreshMouseMode()
{
    mouseSound.setToggleState(!globalOpen && !slotFxPage, juce::dontSendNotification);
    mouseFx.setToggleState(!globalOpen && slotFxPage, juce::dontSendNotification);
    mouseGlobal.setToggleState(globalOpen, juce::dontSendNotification);
    for (auto* button : { &mouseAudition, &mouseRename, &mousePresets, &mouseSave, &mouseActions, &mouseFiles, &mouseResetSound })
        button->setVisible(button->isEnabled() && (!globalOpen || button == &mouseFiles || button == &mouseActions));
    for (auto* button : { &initialize, &clearSlots, &help })
        button->setVisible(button->isEnabled() && !globalOpen);
    // Reset stays visible even for an empty page (disabled), but not in an overlay.
    reset.setVisible(knobGrid != nullptr && knobGrid->isVisible());
    resized();
    designSurface.repaint();
}

int LR608AudioProcessorEditor::selectedSlotMidiNote() const
{
    return juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotNoteId(selectedSlot))->load());
}
void LR608AudioProcessorEditor::resetSoundToBaseline()
{
    if(globalOpen){announce("Reset Sound is available in the Slot area");return;}
    const auto result=processor.resetSlotSoundToBaseline(selectedSlot);
    if(result.failed()){announce(result.getErrorMessage());return;}
    syncSlotBar(true,false);announce("Sound reset to loaded preset. Slot "+slotDisplayName(selectedSlot));
}
void LR608AudioProcessorEditor::copyParameterValue(juce::Component* focus)
{
    if(focus==nullptr)focus=juce::Component::getCurrentlyFocusedComponent();
    const bool slotArea=focus==&slotGridSelector||focus==&slotValue;
    if(auto* param=slotArea?selectedSlotAutomationParameter():selectedGridAutomationParameter())
    {
        juce::SystemClipboard::copyTextToClipboard(param->getCurrentValueAsText());announce("Parameter value copied");
    }
    else announce("No parameter selected");
}
bool LR608AudioProcessorEditor::applyShortcutSettings(const lr608::shortcuts::Settings& proposed)
{
    if (!proposed.save()) return false;
    shortcutSettings = proposed;
    shortcutSettings.publishMidi(processor.midiCommandRouter);
    themeKeyDown = false;
    syncMidiShortcutMode(true);
    refreshShortcutHints();
    return true;
}

void LR608AudioProcessorEditor::chooseShortcutFile(bool saving, const lr608::shortcuts::Settings& snapshot, bool fromEditor)
{
    if (soundFileDialogOpen) return;
    const auto folder=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LR-608").getChildFile("Shortcuts");
    if (folder.createDirectory().failed()) { announce("Cannot create Shortcuts folder"); return; }
    auto* current=juce::Component::getCurrentlyFocusedComponent();
    if(current==nullptr || !isParentOf(current)) current=&mainFocusFallback();
    const auto focus=juce::Component::SafePointer<juce::Component>(current);
    soundFileDialogOpen=true; syncMidiShortcutMode(true);
    soundFileChooser=std::make_unique<juce::FileChooser>(saving ? "Save Shortcuts" : "Load Shortcuts", saving ? folder.getChildFile("Shortcuts.xml") : folder, "*.xml", true);
    soundFileChooser->launchAsync(juce::FileBrowserComponent::canSelectFiles | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode),
        [safe=juce::Component::SafePointer(this),saving,snapshot,fromEditor,focus](const juce::FileChooser& chooser)
    {
        if(safe==nullptr)return;
        const auto selected=chooser.getResult();
        juce::MessageManager::callAsync([safe,saving,snapshot,fromEditor,focus,selected]
        {
            if(safe==nullptr)return;
            safe->soundFileChooser.reset(); safe->soundFileDialogOpen=false; safe->syncMidiShortcutMode(true);
            lr608::shortcuts::Settings loaded;
            bool useLoaded=false;
            juce::String message;
            if(selected!=juce::File())
            {
                if(saving)
                {
                    const auto file=selected.withFileExtension(".xml");
                    if(file!=selected && file.existsAsFile())message="File exists. Select the full XML file name to confirm overwrite";
                    else if(file==lr608::shortcuts::Settings::file())message="Choose a separate export file";
                    else message=snapshot.save(file)?"Shortcuts saved":"Could not save shortcuts";
                }
                else
                {
                    bool valid=false;
                    loaded=lr608::shortcuts::Settings::load(selected,&valid);
                    if(!valid)message="Invalid shortcut file. Assignments unchanged";
                    else if(fromEditor){useLoaded=true;message="Shortcuts loaded. Press OK to save or Cancel to discard.";}
                    else message=safe->applyShortcutSettings(loaded)?"Shortcuts loaded":"Could not apply shortcuts";
                }
            }
            if(fromEditor)safe->shortcutEditor.fileFinished(useLoaded?&loaded:nullptr,message,saving);
            else { if(focus!=nullptr) safe->requestShortcutFocus(*focus); if(message.isNotEmpty())safe->announce(message); }
        });
    });
}

void LR608AudioProcessorEditor::changeShortcutState(int action)
{
    if(action==14)
    {
        auto proposed=shortcutSettings; proposed.enabled=!proposed.enabled;
        announce(applyShortcutSettings(proposed)?(proposed.enabled?"Shortcuts enabled":"Shortcuts disabled"):"Could not save shortcuts");
        return;
    }
    const auto focus=juce::Component::SafePointer<juce::Component>(juce::Component::getCurrentlyFocusedComponent());
    soundFileDialogOpen=true;syncMidiShortcutMode(true);
    showAccessibleConfirmation(action==15?"Clear All Shortcuts":"Reset All Shortcuts",
        action==15?"Remove every keyboard and MIDI assignment?":"Restore default keyboard assignments and clear MIDI assignments?", "OK",
        [safe=juce::Component::SafePointer(this),action,focus](int result)
        {
            if(safe==nullptr)return;
            safe->soundFileDialogOpen=false;safe->syncMidiShortcutMode(true);
            if(result!=0)
            {
                auto proposed=safe->shortcutSettings;
                if(action==15)proposed.clear();else proposed.reset();
                safe->announce(safe->applyShortcutSettings(proposed)?(action==15?"All assignments cleared":"Shortcuts reset"):"Could not save shortcuts");
            }
            if(focus!=nullptr)safe->requestShortcutFocus(*focus);
        });
}

void LR608AudioProcessorEditor::showCommandMenu(const juce::String& title,juce::PopupMenu& menu,
    juce::Component* target,bool keyboard,std::function<void(int)> callback,int initialRow)
{
    if (!keyboard)
    {
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),std::move(callback));
        return;
    }
    auto* current=juce::Component::getCurrentlyFocusedComponent();
    if(current==nullptr || !isParentOf(current) || !current->isShowing())current=&mainFocusFallback();
    // Numeric text boxes are transient; the associated Value control is stable.
    if(parameterValue.isParentOf(current))current=&parameterValue;
    const auto focus=juce::Component::SafePointer<juce::Component>(current);
    pendingShortcutFocusTarget=nullptr;
    mousePopupOpen=true;
    setMainControlsEnabled(false);
    accessibleMenu.open(title,menu,[safe=juce::Component::SafePointer(this),focus,callback=std::move(callback)](int id)
    {
        if(safe==nullptr)return;
        safe->mousePopupOpen=false;
        safe->setMainControlsEnabled(true);
        auto* target=focus.getComponent();
        if(target==nullptr||!target->isShowing()||!target->isEnabled())target=&safe->mainFocusFallback();
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        target->grabKeyboardFocus();
        if(auto* h=target->getAccessibilityHandler())h->grabFocus();
        if(callback)callback(id);
    },initialRow);
}
void LR608AudioProcessorEditor::showAccessibleConfirmation(const juce::String& title,const juce::String& question,
    const juce::String& confirm,std::function<void(int)> callback)
{
    juce::PopupMenu choices;
    choices.addItem(1,confirm); choices.addItem(2,"Cancel");
    showCommandMenu(title+". "+question,choices,this,true,[callback=std::move(callback)](int id)
    { if(callback)callback(id==1?1:0); },1);
}

void LR608AudioProcessorEditor::showFileMenu(bool keyboard)
{
    if(soundFileDialogOpen||mousePopupOpen||shortcutEditor.isVisible()||aboutOpen||presetBrowserOpen||presetSaveOpen||slotNameEditorOpen||slotReportOpen)return;
    juce::PopupMenu menu;
    menu.addItem(1,"Save Sound to File",!globalOpen);menu.addItem(2,"Load Sound from File",!globalOpen);
    menu.addSeparator();menu.addItem(3,"Save Layer to File",!globalOpen);menu.addItem(4,"Load Layer from File",!globalOpen);
    menu.addSeparator();menu.addItem(11,"Edit Shortcuts");menu.addItem(12,"Save Shortcuts");menu.addItem(13,"Load Shortcuts");
    menu.addItem(14,shortcutSettings.enabled?"Disable Shortcuts":"Enable Shortcuts");menu.addItem(15,"Clear All Shortcuts");menu.addItem(16,"Reset All Shortcuts");
    menu.addSeparator();juce::PopupMenu zoom;zoom.addItem(7,"50%",true,zoom50.getToggleState());zoom.addItem(8,"75%",true,zoom75.getToggleState());zoom.addItem(9,"100%",true,zoom100.getToggleState());zoom.addItem(10,"125%",true,zoom125.getToggleState());menu.addSubMenu("Zoom",zoom);
    auto* current=juce::Component::getCurrentlyFocusedComponent();
    if(current==nullptr || !isParentOf(current))current=&mainFocusFallback();
    const auto focus=juce::Component::SafePointer<juce::Component>(current);
    const int slotAtOpen=selectedSlot;
    mousePopupOpen=true;syncMidiShortcutMode();
    showCommandMenu("File",menu,&mouseFiles,keyboard,[safe=juce::Component::SafePointer(this),focus,slotAtOpen](int id)
    {
        if(safe==nullptr)return;
        safe->mousePopupOpen=false;safe->syncMidiShortcutMode();
        if(!safe->mouseFiles.isEnabled())return;
        safe->restoreMenuFocus(focus.getComponent());
        if(id>=1&&id<=4 && !safe->globalOpen && safe->selectedSlot==slotAtOpen)safe->chooseSoundLayerFile(id>=3,id==1||id==3);
        if(id>=7&&id<=10)safe->applyZoom(0.5f+0.25f*float(id-7));
        if(id==11){safe->openShortcutEditor();if(safe->shortcutEditor.isVisible() && focus!=nullptr)safe->shortcutReturnFocus=focus;}
        if(id==12||id==13)safe->chooseShortcutFile(id==12,safe->shortcutSettings,false);
        if(id>=14&&id<=16)safe->changeShortcutState(id);
    });
}
void LR608AudioProcessorEditor::chooseSoundLayerFile(bool isLayer,bool saving)
{
    if(globalOpen||soundFileDialogOpen)return;
    const auto destination=isLayer?selectedSlotMidiNote():selectedSlot;
    const auto kind=juce::String(isLayer?"Layer":"Sound");
    const auto ext=juce::String(isLayer?".LR608Layer":".LR608Sound");
    const auto folder=processor.presetManager.getLibraryRoot().getChildFile("Exports").getChildFile(isLayer?"Layers":"Sounds");
    if(folder.createDirectory().failed()){announce("Cannot create export folder");return;}
    juce::String data;
    if(saving)
    {
        int count=0;
        data=isLayer?processor.copyMidiKeyToText(destination,false,count,true):processor.copySlotSoundToText(destination,processor.getSlotName(destination));
        if(data.isEmpty()){announce("Nothing to save");return;}
    }
    auto name=isLayer?"Layer "+juce::String(destination):processor.getSlotName(destination);
    if(name.isEmpty())name="Sound "+juce::String(destination+1);
    name=juce::File::createLegalFileName(name);
    const auto suggested=saving?folder.getChildFile(name+ext):folder;
    auto returnFocus=juce::Component::SafePointer<juce::Component>(juce::Component::getCurrentlyFocusedComponent());
    soundFileDialogOpen=true;syncMidiShortcutMode();
    soundFileChooser=std::make_unique<juce::FileChooser>((saving?"Save ":"Load ")+kind,suggested,"*"+ext,true);
    soundFileChooser->launchAsync(juce::FileBrowserComponent::canSelectFiles | (saving?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode),
        [safe=juce::Component::SafePointer(this),isLayer,saving,destination,data,ext,kind,returnFocus](const juce::FileChooser& chooser)
    {
        if(safe==nullptr)return;
        auto file=chooser.getResult();
        // Finish on the message queue, not inside the native chooser callback.
        juce::MessageManager::callAsync([safe,isLayer,saving,destination,data,ext,kind,returnFocus,file]() mutable
        {
            if(safe==nullptr)return;
            safe->soundFileChooser.reset();
            safe->soundFileDialogOpen=false;safe->syncMidiShortcutMode();
            if(returnFocus!=nullptr&&safe->isParentOf(returnFocus.getComponent())&&returnFocus->isShowing())safe->requestShortcutFocus(*returnFocus);
            if(file==juce::File())return;
            if(saving)
            {
                if(!file.hasFileExtension(ext))
                {
                    file=file.withFileExtension(ext);
                    if(file.existsAsFile()){safe->announce("File exists. Select the full file name to confirm overwrite");return;}
                }
                safe->announce(file.replaceWithText(data,false,false,"\n")?kind+" saved. "+file.getFileName():"Cannot save "+kind);
                return;
            }
            if(!isLayer&&safe->processor.isSlotLayerAllocated(destination))
            {
                safe->soundFileDialogOpen=true;safe->syncMidiShortcutMode();
                safe->showAccessibleConfirmation("Load Sound","Replace the sound in Slot "+juce::String(destination+1)+"?","Replace",
                    [safe,file,destination,returnFocus](int answer)
                    {
                        if(safe==nullptr)return;
                        safe->soundFileDialogOpen=false;safe->syncMidiShortcutMode();
                        if(answer!=0)safe->importSoundLayerFile(file,false,destination);
                        if(returnFocus!=nullptr&&safe->isParentOf(returnFocus.getComponent())&&returnFocus->isShowing())safe->requestShortcutFocus(*returnFocus);
                    });
            }
            else safe->importSoundLayerFile(file,isLayer,destination);
        });
    });
}
void LR608AudioProcessorEditor::importSoundLayerFile(const juce::File& file,bool isLayer,int destination)
{
    if(!file.existsAsFile()||file.getSize()>16*1024*1024){announce("Invalid file or file too large");return;}
    if(isLayer)
    {
        int count=0;const auto result=processor.pasteMidiKeyFromText(destination,file.loadFileAsString(),count,true);
        if(result.failed()){announce(result.getErrorMessage());return;}
        refreshSlotNames();syncSlotBar(true,false);announce(juce::String(count)+" layers loaded on MIDI Note "+juce::String(destination));
    }
    else
    {
        juce::String name;const auto result=processor.pasteSlotSoundFromText(destination,file.loadFileAsString(),name);
        if(result.failed()){announce(result.getErrorMessage());return;}
        selectedSlot=destination;refreshSlotNames();syncSlotBar(true,false);announce("Sound loaded. Slot "+slotDisplayName(destination));
    }
}

void LR608AudioProcessorEditor::showMouseActions(bool keyboard)
{
    if (mousePopupOpen || soundFileDialogOpen || shortcutEditor.isVisible() || aboutOpen || presetBrowserOpen || presetSaveOpen || slotNameEditorOpen || slotReportOpen) return;
    juce::PopupMenu menu;
    menu.addItem(1, "Previous preset", !globalOpen); menu.addItem(2, "Next preset", !globalOpen);
    menu.addSeparator();
    menu.addItem(3, "Initialize", !globalOpen); menu.addItem(4, "Clear All Slots", !globalOpen);
    menu.addSeparator();
    menu.addItem(5, "Reset Sound to Loaded Preset", !globalOpen); menu.addItem(6, "Copy Parameter Value");
    menu.addSeparator();
    const int note=selectedSlotMidiNote();
    const int slotAtOpen=selectedSlot;
    juce::PopupMenu layers;
    layers.addItem(7, "Copy layers of MIDI Note " + juce::String(note));
    layers.addItem(8, "Cut layers of MIDI Note " + juce::String(note));
    layers.addItem(9, "Paste layers to MIDI Note " + juce::String(note));
    layers.addSeparator();
    layers.addItem(10, "Delete selected layer", processor.isSlotLayerAllocated(selectedSlot));
    layers.addItem(11, "Delete all layers of MIDI Note " + juce::String(note));
    menu.addSubMenu("Edit MIDI Note / Layers", layers, !globalOpen);
    menu.addItem(12, "Slot report", !globalOpen);
    menu.addItem(13, "MIDI keyboard editing", !globalOpen, midiKeyboardModeEnabled);
    menu.addSeparator();
    menu.addItem(14, "Edit Shortcuts");
    auto* current=juce::Component::getCurrentlyFocusedComponent();
    if(current==nullptr || !isParentOf(current))current=&mainFocusFallback();
    const auto focus=juce::Component::SafePointer<juce::Component>(current);
    mousePopupOpen=true;syncMidiShortcutMode();
    showCommandMenu("Actions",menu,&mouseActions,keyboard,
        [safe = juce::Component::SafePointer(this),focus,note,slotAtOpen](int result)
        {
            if (safe == nullptr) return;
            safe->mousePopupOpen=false;safe->syncMidiShortcutMode();
            if (!safe->mouseActions.isEnabled()) return;
            if (result != 0 && result != 6 && result != 14 && (safe->globalOpen || safe->selectedSlot!=slotAtOpen)) return;
            safe->restoreMenuFocus(focus.getComponent());
            if (result>=7 && result<=11 && safe->selectedSlotMidiNote()!=note) return;
            switch (result) {
                case 1: safe->changePreset(-1); break;
                case 2: safe->changePreset(1); break;
                case 3: safe->initializeAll(); break;
                case 4: safe->clearAllSlots(); break;
                case 5: safe->resetSoundToBaseline(); break;
                case 6: safe->copyParameterValue(focus.getComponent()); break;
                case 7: safe->copyMidiKey(false,note); break;
                case 8: safe->copyMidiKey(true,note); break;
                case 9: safe->pasteMidiKey(note); break;
                case 10: safe->clearCurrentMidiLayer(note); break;
                case 11: safe->clearMidiKey(note); break;
                case 12: safe->openSlotReport(); break;
                case 13: safe->toggleMidiKeyboardMode(); break;
                case 14: safe->openShortcutEditor(); if(safe->shortcutEditor.isVisible() && focus!=nullptr)safe->shortcutReturnFocus=focus; break;
                default: break;
            }
        });
}

void LR608AudioProcessorEditor::selectParameter()
{
    const auto item = parameterSelector.getSelectedItemIndex();
    if (! juce::isPositiveAndBelow (item, static_cast<int> (visibleCatalogIndices.size())))
        return;
    const auto& descriptor = lr608::generated::parameters[visibleCatalogIndices[item]];
    attachment.reset();
    if (knobGrid != nullptr) knobGrid->setSelectedParameter(descriptor.id,
        !mouseParameterSelecting && (parameterSelector.hasKeyboardFocus(true) || parameterValue.hasKeyboardFocus(true)));
    parameterValue.setTitle ("Value. " + visibleNames[item]);
    parameterValue.setName ("Value. " + visibleNames[item]);
    auto valueHint = shortcutSettings.hint("value");
    if (const auto numericHint = shortcutSettings.hint("numeric"); numericHint.isNotEmpty())
        valueHint += (valueHint.isEmpty() ? juce::String() : juce::String(", ")) + "Edit " + numericHint;
    parameterValue.setDescription(valueHint);
    {
        const juce::ScopedValueSetter<bool> attachmentGuard(parameterAttachmentChanging, true);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, descriptor.id, parameterValue);
    }
    parameterSelector.setDescription({});
    syncGridAutomationIndicator();
    // A page/slot rebuild may recreate the ComboBox items even for the same
    // host parameter. Restore its active suffix without moving NVDA focus.
    if (observedGridAutomationState == 1
        && observedGridAutomationParameter == selectedGridAutomationParameter())
        updateParameterLabel();
}

void LR608AudioProcessorEditor::updateParameterLabel()
{
    const auto item = parameterSelector.getSelectedItemIndex();
    if (! juce::isPositiveAndBelow (item, static_cast<int> (visibleCatalogIndices.size())))
        return;
    auto label = visibleNames[item];
    const auto catalog=visibleCatalogIndices[item];
    const auto id=juce::String(lr608::generated::parameters[catalog].id);
    if (auto* parameter = processor.parameters.getParameter (id))
        label += ", " + parameter->getCurrentValueAsText();
    if (observedGridAutomationState == 1
        && observedGridAutomationParameter == selectedGridAutomationParameter())
        label += ", Auto";
    if (parameterSelector.getItemText(item) == label) return;
    parameterSelector.changeItemText (item + 1, label);
    parameterSelector.setSelectedId (item + 1, juce::dontSendNotification);
}

void LR608AudioProcessorEditor::selectRelativePage (int delta)
{
    const auto next = juce::jlimit (1, static_cast<int> (std::size (lr608::generated::pages)),
                                    pageSelector.getSelectedId() + delta);
    if (next == pageSelector.getSelectedId())
        return;
    pageSelector.setSelectedId (next, juce::dontSendNotification);
    updateParameterList();
    announcePage();
    requestShortcutFocus (parameterSelector);
}

void LR608AudioProcessorEditor::selectPageByInitial (juce::juce_wchar initial)
{
    std::vector<int> matches;
    const auto wanted = juce::CharacterFunctions::toLowerCase (initial);
    for (int page = 0; page < static_cast<int> (std::size (lr608::generated::pages)); ++page)
    {
        const auto name = juce::String (lr608::generated::pages[page].name);
        if (name.isNotEmpty() && juce::CharacterFunctions::toLowerCase (name[0]) == wanted)
            matches.push_back (page + 1);
    }
    if (matches.empty())
        return;
    auto target = matches.front();
    if (const auto found = std::find (matches.begin(), matches.end(), pageSelector.getSelectedId());
        found != matches.end())
        target = std::next (found) == matches.end() ? matches.front() : *std::next (found);
    pageSelector.setSelectedId (target, juce::dontSendNotification);
    updateParameterList();
    announcePage();
    requestShortcutFocus (parameterSelector);
}

void LR608AudioProcessorEditor::setListIndex (int target, bool notifyAccessibility)
{
    if (! visibleCatalogIndices.empty())
    {
        const auto bounded=juce::jlimit (0, static_cast<int> (visibleCatalogIndices.size()) - 1, target);
        if(bounded==parameterSelector.getSelectedItemIndex())return;
        parameterSelector.setSelectedItemIndex (bounded,notifyAccessibility?juce::sendNotificationSync:juce::dontSendNotification);
        if(!notifyAccessibility)selectParameter();
        if(!globalOpen)saveUiPosition(true);
    }
}

void LR608AudioProcessorEditor::moveInGrid (int rowDelta, int columnDelta)
{
    const auto current = parameterSelector.getSelectedItemIndex();
    const auto count = static_cast<int> (visibleCatalogIndices.size());
    if (! juce::isPositiveAndBelow (current, count))
        return;
    const auto rows = currentGridRows();
    const auto row = current % rows;
    auto target = current;
    if (rowDelta < 0 && row > 0) --target;
    else if (rowDelta > 0 && row + 1 < rows && current + 1 < count) ++target;
    else if (columnDelta < 0 && current >= rows) target -= rows;
    else if (columnDelta > 0 && current + rows < count) target += rows;
    setListIndex (target);
}

bool LR608AudioProcessorEditor::selectNextParameterStartingWith (juce::juce_wchar character,
                                                                  bool backwards)
{
    if (visibleNames.empty())
        return true;

    const auto current = parameterSelector.getSelectedItemIndex();
    const auto found = parameterSearch.next (
        static_cast<wchar_t> (character), current < 0 ? 0 : current,
        static_cast<int> (visibleNames.size()), backwards ? -1 : 1,
        juce::Time::getMillisecondCounter(),
        // Match the name only: the ComboBox label also contains a live value.
        [this] (int index)
        {
            return std::wstring (visibleNames[static_cast<std::size_t> (index)]
                                    .trimStart().toWideCharPointer());
        });
    if (found >= 0 && found != current)
        setListIndex (found);
    // Even when there is no match, consume the key so JUCE's native
    // one-character ComboBox search cannot override the progressive prefix.
    return true;
}

void LR608AudioProcessorEditor::changeStepWidth (int direction)
{
    const auto next = juce::jlimit (0, static_cast<int> (std::size (stepWidths)) - 1,
                                    stepWidthIndex + direction);
    if (next != stepWidthIndex)
    {
        stepWidthIndex = next;
        announce ("Step " + juce::String (stepWidths[stepWidthIndex]));
    }
}

void LR608AudioProcessorEditor::changeValue (int direction, bool pageStep)
{
    const auto item = parameterSelector.getSelectedItemIndex();
    if (! juce::isPositiveAndBelow (item, static_cast<int> (visibleCatalogIndices.size())))
        return;
    const auto catalog=visibleCatalogIndices[item];
    const auto& descriptor = lr608::generated::parameters[catalog];
    if (auto* parameter = processor.parameters.getParameter (descriptor.id))
    {
        const auto current = parameter->convertFrom0to1 (parameter->getValue());
        const auto isChoice = juce::String (descriptor.choices).isNotEmpty();
        const auto multiplier = isChoice ? 1.0 : stepWidths[stepWidthIndex] * (pageStep ? valuePageStep : 1);
        auto next = juce::jlimit (descriptor.minimum, descriptor.maximum,
                                 current + descriptor.step * multiplier * direction);
        next = descriptor.minimum + std::round ((next - descriptor.minimum) / descriptor.step) * descriptor.step;
        if(std::abs(next-current)<descriptor.step*0.001)return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (next)));
        parameter->endChangeGesture();
        handleContextualParameterChange (descriptor.id);
        updateParameterLabel();
        announce (parameter->getCurrentValueAsText());
    }
}

void LR608AudioProcessorEditor::setValueBoundary (bool maximum)
{
    const auto item = parameterSelector.getSelectedItemIndex();
    if (item < 0) return;
    const auto catalog=visibleCatalogIndices[item];
    const auto& descriptor = lr608::generated::parameters[catalog];
    if (auto* parameter = processor.parameters.getParameter (descriptor.id))
    {
        const auto current=parameter->convertFrom0to1(parameter->getValue());
        const auto target=maximum?descriptor.maximum:descriptor.minimum;
        if(std::abs(current-target)<descriptor.step*0.001)return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (
            static_cast<float> (target)));
        parameter->endChangeGesture();
        handleContextualParameterChange (descriptor.id);
        updateParameterLabel();
        announce (parameter->getCurrentValueAsText());
    }
}

void LR608AudioProcessorEditor::focusValueAndAnnounce()
{
    const auto item = parameterSelector.getSelectedItemIndex();
    if (! juce::isPositiveAndBelow (item, static_cast<int> (visibleCatalogIndices.size())))
        return;
    auto message = "Value. " + visibleNames[item];
    const auto catalog=visibleCatalogIndices[item];const auto id=juce::String(lr608::generated::parameters[catalog].id);
    if (auto* parameter = processor.parameters.getParameter (id))
        message += ", " + parameter->getCurrentValueAsText();
    if (observedGridAutomationState == 1
        && observedGridAutomationParameter == selectedGridAutomationParameter())
        message += ", Auto";
    requestShortcutFocus (parameterValue);
    status.setText (message, juce::dontSendNotification);
}

void LR608AudioProcessorEditor::copyMidiKey(bool cut, int explicitNote)
{
    if(explicitNote<0 && !requireMidiKeyboardMode())return;
    if(globalOpen){announce("MIDI key copy is available in the Slot area");return;}
    const auto note=explicitNote>=0?explicitNote:midiEditingNote;if(note<0){announce("Press a MIDI key before copying");return;}
    int layers=0;const auto text=processor.copyMidiKeyToText(note,cut,layers);
    if(text.isEmpty()){announce("MIDI Note "+juce::String(note)+" is empty");return;}
    juce::SystemClipboard::copyTextToClipboard(text);
    if(cut)syncSlotBar(true);
    announce(juce::String(cut?"Cut ":"Copied ")+juce::String(layers)+(layers==1?" layer from MIDI Note ":" layers from MIDI Note ")+juce::String(note));
}

void LR608AudioProcessorEditor::pasteMidiKey(int explicitNote)
{
    if(explicitNote<0 && !requireMidiKeyboardMode())return;
    if(globalOpen){announce("MIDI key paste is available in the Slot area");return;}
    const auto note=explicitNote>=0?explicitNote:midiEditingNote;if(note<0){announce("Press an empty destination MIDI key before pasting");return;}
    int layers=0;const auto result=processor.pasteMidiKeyFromText(note,juce::SystemClipboard::getTextFromClipboard(),layers);
    if(result.failed()){announce(result.getErrorMessage());return;}
    syncSlotBar(true);saveUiPosition(false);
    announce("Pasted "+juce::String(layers)+(layers==1?" layer to MIDI Note ":" layers to MIDI Note ")+juce::String(note));
}

void LR608AudioProcessorEditor::clearMidiKey(int explicitNote)
{
    if(explicitNote<0 && !requireMidiKeyboardMode())return;
    if(globalOpen){announce("MIDI key delete is available in the Slot area");return;}
    const auto note=explicitNote>=0?explicitNote:midiEditingNote;if(note<0){announce("Press a MIDI key before Delete");return;}
    const auto cleared=processor.clearMidiKey(note);
    if(cleared==0){announce("MIDI Note "+juce::String(note)+" is already empty");return;}
    syncSlotBar(true);saveUiPosition(false);
    announce("Deleted "+juce::String(cleared)+(cleared==1?" layer from MIDI Note ":" layers from MIDI Note ")+juce::String(note));
}

void LR608AudioProcessorEditor::clearCurrentMidiLayer(int explicitNote)
{
    if(explicitNote<0 && !requireMidiKeyboardMode())return;
    if(globalOpen){announce("MIDI layer delete is available in the Slot area");return;}
    const auto note=explicitNote>=0?explicitNote:midiEditingNote;
    if(note<0){announce("Press a MIDI key before deleting a layer");return;}
    const auto slotNote=juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotNoteId(selectedSlot))->load());
    if(slotNote!=note||!processor.isSlotLayerAllocated(selectedSlot)){announce("MIDI Note "+juce::String(note)+" has no selected layer");return;}

    const auto deletedLayer=processor.getActiveSlotLayerNumber(note,selectedSlot);
    const auto deletedSlot=selectedSlot;
    if(!processor.clearSlot(deletedSlot)){announce("MIDI Note "+juce::String(note)+" has no selected layer");return;}

    const auto remaining=processor.getLayerSlotsForMidiNote(note);
    if(!remaining.empty())selectedSlot=remaining[std::size_t(juce::jlimit(0,int(remaining.size())-1,deletedLayer-1))];
    midiCycleSlots[std::size_t(note)]=remaining.empty()?-1:selectedSlot;
    refreshSlotNames();syncSlotBar(true);saveUiPosition(false);
    announce("Deleted Layer "+juce::String(deletedLayer)+" from MIDI Note "+juce::String(note)
             +(remaining.empty()?". MIDI Note is now empty":". "+juce::String(remaining.size())+(remaining.size()==1?" layer remains":" layers remain")));
}

void LR608AudioProcessorEditor::toggleMidiKeyboardMode()
{
    midiKeyboardModeEnabled=!midiKeyboardModeEnabled;midiEditingNote=-1;midiCycleSlots.fill(-1);
    // Notes received while the mode was Off must never become an editing
    // source or destination when it is enabled later.
    lastMidiNavigationEvent=processor.getMidiNavigationEvent();
    announce(midiKeyboardModeEnabled?"MIDI keyboard editing on. Play a MIDI key":"MIDI keyboard editing off");
}

bool LR608AudioProcessorEditor::requireMidiKeyboardMode()
{
    if(midiKeyboardModeEnabled)return true;
    announce("MIDI keyboard editing off. Enable MIDI keyboard editing first");return false;
}

void LR608AudioProcessorEditor::changePreset (int direction)
{
    juce::String name;
    int number = 0;
    const auto result = processor.presetManager.loadRelativePreset (direction, name, number);
    if (result.failed())
    {
        announce (result.getErrorMessage());
        return;
    }
    refreshAfterPresetChange();
    announce ("Preset " + juce::String (number) + ". " + name + (keyboardTheme && parameterSelector.hasKeyboardFocus(true) ? ", Keyboard" : ""));
}

void LR608AudioProcessorEditor::refreshAfterPresetChange()
{
    mouseGridContext.clear(); // a different kit invalidates old graphical commands
    selectedSlot=juce::jlimit(0,lr608::slotCount-1,int(processor.parameters.state.getProperty("uiSelectedSlot",selectedSlot)));
    for(int slot=0;slot<lr608::slotCount;++slot)rememberedGridIndices[slot]=processor.getSlotGridPosition(slot);
    refreshSlotNames();
    syncSlotBar(true);
}

juce::String LR608AudioProcessorEditor::slotDisplayName(int slot)const
{
    const auto number=juce::String(slot+1),name=processor.getSlotName(slot);
    return name.isEmpty()?number:name+", "+number;
}

void LR608AudioProcessorEditor::refreshSlotNames()
{
    for(int slot=0;slot<lr608::slotCount;++slot)slotSelector.changeItemText(slot+1,slotDisplayName(slot));
    // JUCE does not refresh the selected label in changeItemText. Without
    // this, the next arrow treats the ComboBox as unselected and jumps to 128.
    slotSelector.setSelectedId(selectedSlot+1,juce::dontSendNotification);
}

void LR608AudioProcessorEditor::showSlotNameEditor()
{
    if(slotNameEditorOpen||slotReportOpen||globalOpen||presetBrowserOpen||presetSaveOpen)return;
    slotNameReturnFocus=juce::Component::getCurrentlyFocusedComponent();
    slotNameEditorOpen=true;setMainControlsEnabled(false);
    slotNameLabel.setText("Name for Slot "+juce::String(selectedSlot+1),juce::dontSendNotification);
    slotNameEditor.setDescription("Type a name for Slot "+juce::String(selectedSlot+1)+". Leave it empty to remove the name");
    slotNameEditor.setText(processor.getSlotName(selectedSlot),false);slotNameEditor.selectAll();
    for(auto*c:std::array<juce::Component*,4>{&slotNameLabel,&slotNameEditor,&slotNameConfirm,&slotNameCancel}){c->setVisible(true);c->toFront(false);}
    repaint();slotNameEditor.grabKeyboardFocus();announce("Rename Slot "+juce::String(selectedSlot+1));
}

void LR608AudioProcessorEditor::closeSlotNameEditor()
{
    if(!slotNameEditorOpen)return;slotNameEditorOpen=false;
    for(auto*c:std::array<juce::Component*,4>{&slotNameLabel,&slotNameEditor,&slotNameConfirm,&slotNameCancel})c->setVisible(false);
    setMainControlsEnabled(true);repaint();
    auto* target=slotNameReturnFocus.getComponent();slotNameReturnFocus=nullptr;
    if(target==nullptr||!isParentOf(target)||!target->isShowing()||!target->isEnabled())target=&slotGridSelector;
    requestShortcutFocus(*target);
}

void LR608AudioProcessorEditor::commitSlotName()
{
    if(!slotNameEditorOpen)return;const auto name=slotNameEditor.getText().trim().substring(0,48);processor.setSlotName(selectedSlot,name);refreshSlotNames();closeSlotNameEditor();
    announce(name.isEmpty()?"Slot "+juce::String(selectedSlot+1)+" name removed":"Slot "+name+", "+juce::String(selectedSlot+1));
}

void LR608AudioProcessorEditor::handleSlotReportShortcut()
{
    const auto now=juce::Time::getMillisecondCounterHiRes();
    if(lastSlotReportShortcutMs>0.0&&now-lastSlotReportShortcutMs<=700.0)
    {
        lastSlotReportShortcutMs=0.0;openSlotReport();return;
    }
    lastSlotReportShortcutMs=now;
    int filled=0;for(int slot=0;slot<lr608::slotCount;++slot)if(processor.isSlotLayerAllocated(slot))++filled;
    announce(juce::String(filled)+" Filled Slots. "+juce::String(lr608::slotCount-filled)+" Empty Slots");
}

void LR608AudioProcessorEditor::refreshSlotReport()
{
    slotReportFilledEntries.clear();slotReportEmptyEntries.clear();
    std::array<bool,128> noteAdded{};int filledCount=0;
    for(int slot=0;slot<lr608::slotCount;++slot)
    {
        const auto engine=juce::jlimit(0,lr608::slotEngineCount-1,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotEngineId(slot))->load()));
        if(!processor.isSlotLayerAllocated(slot)){slotReportEmptyEntries.push_back({"Slot, "+slotDisplayName(slot)+". Empty",slot});continue;}
        ++filledCount;
    }
    for(int slot=0;slot<lr608::slotCount;++slot)
    {
        const auto engine=juce::jlimit(0,lr608::slotEngineCount-1,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotEngineId(slot))->load()));
        if(!processor.isSlotLayerAllocated(slot))continue;
        const auto note=juce::jlimit(0,127,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotNoteId(slot))->load()));
        const auto layers=processor.getActiveSlotCountForMidiNote(note);
        if(layers>1)
        {
            if(noteAdded[std::size_t(note)])continue;noteAdded[std::size_t(note)]=true;
            juce::String slotNumbers;
            const auto orderedLayers=processor.getLayerSlotsForMidiNote(note);
            const auto first=orderedLayers.front();
            for(const auto member:orderedLayers)
            {
                if(slotNumbers.isNotEmpty())slotNumbers+=", ";slotNumbers+=slotDisplayName(member);
            }
            const auto firstEngine=juce::jlimit(0,lr608::slotEngineCount-1,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotEngineId(first))->load()));
            slotReportFilledEntries.push_back({"Layers, "+juce::String(layers)+". MIDI Note "+juce::String(note)+". Slots, "+slotNumbers+". First Engine, "+lr608::slotEngines[firstEngine].name,first});
        }
        else slotReportFilledEntries.push_back({"Slot, "+slotDisplayName(slot)+". Engine, "+lr608::slotEngines[engine].name+". MIDI Note "+juce::String(note),slot});
    }
    slotReportSummary.setText(juce::String(filledCount)+" Filled Slots. "+juce::String(lr608::slotCount-filledCount)+" Empty Slots",juce::dontSendNotification);
    slotReportFilledLabel.setText("Filled Slots, "+juce::String(filledCount)+". "+juce::String(slotReportFilledEntries.size())+" report entries",juce::dontSendNotification);
    slotReportEmptyLabel.setText("Empty Slots, "+juce::String(lr608::slotCount-filledCount),juce::dontSendNotification);
    slotReportFilled.updateContent();slotReportEmpty.updateContent();
}

void LR608AudioProcessorEditor::openSlotReport()
{
    if(slotReportOpen||globalOpen||presetBrowserOpen||presetSaveOpen||slotNameEditorOpen)return;
    slotReportReturnFocus=juce::Component::getCurrentlyFocusedComponent();
    refreshSlotReport();slotReportOpen=true;setMainControlsEnabled(false);
    for(auto*c:std::array<juce::Component*,6>{&slotReportSummary,&slotReportFilledLabel,&slotReportEmptyLabel,&slotReportFilled,&slotReportEmpty,&slotReportClose}){c->setVisible(true);c->toFront(false);}
    if(!slotReportFilledEntries.empty())slotReportFilled.selectRow(0);if(!slotReportEmptyEntries.empty())slotReportEmpty.selectRow(0);repaint();
    juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]
    {
        if(safe==nullptr||!safe->slotReportOpen)return;
        if(!safe->slotReportFilledEntries.empty())safe->slotReportFilled.grabKeyboardFocus();else safe->slotReportEmpty.grabKeyboardFocus();
        safe->announce("Slot report. "+safe->slotReportSummary.getText());
    });
}

void LR608AudioProcessorEditor::closeSlotReport(bool selectedEntry)
{
    if(!slotReportOpen)return;slotReportOpen=false;lastSlotReportShortcutMs=0.0;
    for(auto*c:std::array<juce::Component*,6>{&slotReportSummary,&slotReportFilledLabel,&slotReportEmptyLabel,&slotReportFilled,&slotReportEmpty,&slotReportClose})c->setVisible(false);
    setMainControlsEnabled(true);repaint();
    auto* target=slotReportReturnFocus.getComponent();slotReportReturnFocus=nullptr;
    if(selectedEntry){selectedSlotColumn=0;requestShortcutFocus(slotGridSelector);}
    else if(target!=nullptr&&isParentOf(target)&&target->isShowing()&&target->isEnabled())requestShortcutFocus(*target);
    else requestShortcutFocus(mainFocusFallback());
}

void LR608AudioProcessorEditor::announceSlotReportEntry(bool filled,int row)
{
    const auto&entries=filled?slotReportFilledEntries:slotReportEmptyEntries;
    if(juce::isPositiveAndBelow(row,int(entries.size())))announce(entries[std::size_t(row)].text);
}

void LR608AudioProcessorEditor::activateSlotReportEntry(bool filled,int row)
{
    const auto&entries=filled?slotReportFilledEntries:slotReportEmptyEntries;
    if(!juce::isPositiveAndBelow(row,int(entries.size())))return;const auto destination=entries[std::size_t(row)].destinationSlot;
    processor.captureSlotFromProxy(selectedSlot);const auto item=parameterSelector.getSelectedItemIndex();if(item>=0){if(slotFxPage)rememberedFxGridIndices[selectedSlot]=item;else{rememberedGridIndices[selectedSlot]=item;processor.setSlotGridPosition(selectedSlot,item);}}
    selectedSlot=destination;selectedSlotColumn=0;saveUiPosition(false);syncSlotBar(true);closeSlotReport(true);
    const auto engine=juce::jlimit(0,lr608::slotEngineCount-1,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotEngineId(destination))->load()));
    announce("Slot, "+slotDisplayName(destination)+(lr608::isOffEngine(engine)?". Empty":". Engine, "+juce::String(lr608::slotEngines[engine].name)));
}

void LR608AudioProcessorEditor::timerCallback()
{
    if (knobGrid != nullptr && knobGrid->isShowing()) knobGrid->refreshValues();
    // Keep the canonical selected label current even when the mouse owns the
    // temporary editor, without changing focus or generating a speech event.
    if (isShowing() && !mouseInteractionActive()) updateParameterLabel();
    drainMidiShortcuts();
    const auto themeChord = shortcutSettings.get("theme");
    if (themeKeyDown && (themeChord == lr608::shortcuts::disabledChord || !juce::KeyPress::isKeyCurrentlyDown(themeChord.code))) themeKeyDown = false;
    if (isShowing() && ++automationRefreshTicks >= 10)
    {
        automationRefreshTicks = 0;
        auto* focus = juce::Component::getCurrentlyFocusedComponent();
        if (focus == &slotGridSelector || focus == &slotValue)
            syncSlotAutomationIndicator(true);
        else if (focus == &parameterSelector || focus == &parameterValue
                 || (focus != nullptr && parameterValue.isParentOf(focus)))
            syncGridAutomationIndicator(true);
    }
    const auto event=processor.getMidiNavigationEvent();if(event==0||event==lastMidiNavigationEvent)return;lastMidiNavigationEvent=event;
    if(!midiKeyboardModeEnabled||soundFileDialogOpen||mouseInteractionActive()
        ||juce::Component::getCurrentlyModalComponent()!=nullptr)return;
    const auto note=int(event&0xffu);midiEditingNote=note;
    if(globalOpen||presetBrowserOpen||presetSaveOpen||slotNameEditorOpen||slotReportOpen||shortcutEditor.isVisible()||!isShowing())return;
    const auto slot=processor.findNextSlotForMidiNote(note,midiCycleSlots[std::size_t(note)]);
    if(slot<0)
    {
        midiCycleSlots[std::size_t(note)]=-1;
        announceMidiNavigation("MIDI Note "+juce::String(note)+". Empty");
        return;
    }
    midiCycleSlots[std::size_t(note)]=slot;
    auto*focused=juce::Component::getCurrentlyFocusedComponent();
    const auto inGrid=focused==&parameterSelector||focused==&parameterValue||(focused!=nullptr&&parameterValue.isParentOf(focused));
    const auto oldGridItem=parameterSelector.getSelectedItemIndex();
    const auto oldCatalog=juce::isPositiveAndBelow(oldGridItem,int(visibleCatalogIndices.size()))?visibleCatalogIndices[std::size_t(oldGridItem)]:-1;
    if(slot!=selectedSlot)
    {
        processor.captureSlotFromProxy(selectedSlot);
        if(inGrid)
        {
            const auto item=parameterSelector.getSelectedItemIndex();
            if(item>=0){if(slotFxPage)rememberedFxGridIndices[selectedSlot]=item;else{rememberedGridIndices[selectedSlot]=item;processor.setSlotGridPosition(selectedSlot,item);}}
        }
        selectedSlot=slot;syncSlotBar(true,false);
        if(inGrid)
        {
            const auto sameParameter=std::find(visibleCatalogIndices.begin(),visibleCatalogIndices.end(),oldCatalog);
            setListIndex(sameParameter!=visibleCatalogIndices.end()?int(std::distance(visibleCatalogIndices.begin(),sameParameter)):oldGridItem,false);
        }
        saveUiPosition(inGrid);
    }
    const auto engine=juce::jlimit(0,lr608::slotEngineCount-1,juce::roundToInt(processor.parameters.getRawParameterValue(lr608::slotEngineId(slot))->load()));
    const auto engineAnnouncement="Engine, "+juce::String(lr608::slotEngines[engine].name);
    const auto layerCount=processor.getActiveSlotCountForMidiNote(note);
    const auto layerNumber=processor.getActiveSlotLayerNumber(note,slot);
    auto message=(layerCount>1?"Layer "+juce::String(layerNumber)+". ":juce::String())+"MIDI Note "+juce::String(note)+". Slot, "+slotDisplayName(slot)+". "+engineAnnouncement;
    const auto location=currentFocusValueAnnouncement();if(location.isNotEmpty()&&location!="Slot, "+slotDisplayName(slot)&&location!=engineAnnouncement)message+=". "+location;
    announceMidiNavigation(message);
}

juce::String LR608AudioProcessorEditor::currentFocusValueAnnouncement() const
{
    auto*focused=juce::Component::getCurrentlyFocusedComponent();
    if(focused==&slotGridSelector)return slotGridSelector.getText();
    if(focused==&slotSelector)return "Slot, "+slotDisplayName(selectedSlot);
    if(focused==&engineSelector)return "Engine, "+engineSelector.getText();
    if(focused==&layerSelector)return "Layer, "+layerSelector.getText();
    if(focused==&noteSelector)return "MIDI Note, "+noteSelector.getText();
    if(focused==&chokeTriggerSelector)return "MIDI Choke Trigger, "+chokeTriggerSelector.getText();
    if(focused==&chokeTargetSelector)return "MIDI Choke Target, "+chokeTargetSelector.getText();
    if(focused==&rollDivisionSelector)return "Roll Division, "+rollDivisionSelector.getText();
    if(focused==&rollShuffleSelector)return "Roll Shuffle, "+rollShuffleSelector.getText();
    if(focused==&rollReductionSelector)return "Roll Second Hit Velocity Reduction, "+rollReductionSelector.getText();
    if(focused==&outputSelector)return "Output, "+outputSelector.getText();
    if(focused==&slotValue)return slotValue.getTitle()+", "+slotValue.getButtonText().fromFirstOccurrenceOf("Value: ",false,false);
    const auto item=parameterSelector.getSelectedItemIndex();
    if(focused==&parameterSelector&&juce::isPositiveAndBelow(item,int(visibleNames.size())))return selectedGridAutomationLine() + (keyboardTheme ? ", Keyboard" : "");
    if((focused==&parameterValue||(focused!=nullptr&&parameterValue.isParentOf(focused)))&&juce::isPositiveAndBelow(item,int(visibleNames.size())))return "Value. "+selectedGridAutomationLine() + (keyboardTheme ? ", Keyboard" : "");
    if(focused!=nullptr)return focused->getTitle().isNotEmpty()?focused->getTitle():focused->getName();
    return {};
}

void LR608AudioProcessorEditor::setMainControlsEnabled(bool enabled)
{
    // Put the backdrop above the dashboard once; nested dialogs already
    // bring their own controls to the front, so do not cover those again.
    if (!enabled && !overlayShade.isVisible())
    {
        overlayShade.setVisible(true);
        overlayShade.toFront(false);
    }
    else if (enabled) overlayShade.setVisible(false);
    if (knobGrid != nullptr) { knobGrid->setEnabled(enabled); knobGrid->setVisible(enabled); }
    for (auto* button : { &mouseSound, &mouseFx, &mouseGlobal, &mouseAudition,
                         &mouseRename, &mousePresets, &mouseSave, &mouseActions, &mouseFiles, &mouseResetSound, &zoom50, &zoom75, &zoom100, &zoom125 })
    {
        button->setEnabled(enabled);
        button->setVisible(enabled && (!globalOpen || button == &mouseSound || button == &mouseFx || button == &mouseGlobal || button == &mouseFiles || button == &mouseActions || button == &zoom50 || button == &zoom75 || button == &zoom100 || button == &zoom125));
    }
    for(auto*control:std::array<juce::Component*,22>{&slotGridSelector,&slotValue,&slotSelector,&engineSelector,&layerSelector,&noteSelector,&chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector,&parameterSelector,&parameterValue,&reset,&initialize,&clearSlots,&previousPreset,&nextPreset,&loadPreset,&savePreset,&help})control->setEnabled(enabled);
    for (auto* button : { &initialize, &clearSlots, &help })
        button->setVisible(enabled && !globalOpen);
    reset.setVisible(enabled);
    if(enabled && visibleCatalogIndices.empty()){parameterValue.setEnabled(false);reset.setEnabled(false);}
    syncMidiShortcutMode();
}

void LR608AudioProcessorEditor::togglePresetBrowser(){if(presetBrowserOpen)closePresetBrowser();else openPresetBrowser();}
void LR608AudioProcessorEditor::openPresetBrowser()
{
    if(presetBrowserOpen)return;if(const auto result=processor.presetManager.ensureLibraryExists();result.failed()){announce(result.getErrorMessage());return;}if(presetSaveOpen)closePresetSave();
    // Remember the control that owned focus before Alt+B.  The browser is a
    // temporary modal surface: closing or confirming it must return the user
    // to the same working area instead of always landing on the Browser button.
    presetBrowserReturnFocus=nullptr;
    presetBrowserReturnSlot=selectedSlot;
    presetBrowserReturnColumn=selectedSlotColumn;
    presetBrowserReturnFxPage=slotFxPage;
    presetBrowserReturnWasInGrid=false;
    presetBrowserReturnGridIndex=parameterSelector.getSelectedItemIndex();
    if(auto* focused=juce::Component::getCurrentlyFocusedComponent())
    {
        for(auto* control:std::array<juce::Component*,22>{&slotGridSelector,&slotValue,&slotSelector,&engineSelector,&layerSelector,&noteSelector,&chokeTriggerSelector,&chokeTargetSelector,&rollDivisionSelector,&rollShuffleSelector,&rollReductionSelector,&outputSelector,&parameterSelector,&parameterValue,&reset,&initialize,&clearSlots,&previousPreset,&nextPreset,&loadPreset,&savePreset,&help})
            if(focused==control||control->isParentOf(focused)){presetBrowserReturnFocus=control;break;}
        presetBrowserReturnWasInGrid=presetBrowserReturnFocus==&parameterSelector;
    }
    if(presetBrowserReturnFocus==nullptr)presetBrowserReturnFocus=&mainFocusFallback();
    presetBrowserOriginalPatch=processor.presetManager.capturePatchSnapshot();presetBrowserPreviewFile={};presetBrowserHasPreview=false;
    const auto root=processor.presetManager.getLibraryRoot();
    presetBrowserDirectory=root;
    const auto remembered=processor.parameters.state.getProperty(presetBrowserDirectoryState).toString();
    int rememberedRow=0;
    if(remembered.isEmpty()||remembered==".")
        rememberedRow=int(processor.parameters.state.getProperty(presetBrowserRowState,0));
    else if(remembered!="<drives>")
    {
        const auto candidate=juce::File::isAbsolutePath(remembered)?juce::File(remembered):root.getChildFile(remembered);
        if(candidate.isDirectory()&&processor.presetManager.isInsideLibrary(candidate))
        {
            presetBrowserDirectory=candidate;
            rememberedRow=int(processor.parameters.state.getProperty(presetBrowserRowState,0));
        }
    }
    presetBrowserOpen=true;setMainControlsEnabled(false);for(auto*c:std::array<juce::Component*,5>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose}){c->setVisible(true);c->toFront(false);}refreshFolderTree();refreshPresetBrowser(rememberedRow);const auto selection=processor.parameters.state.getProperty(presetBrowserSelectionState).toString();if(selection.isNotEmpty()){const auto file=juce::File::isAbsolutePath(selection)?juce::File(selection):root.getChildFile(selection);for(int row=0;row<int(presetBrowserEntries.size());++row)if(presetBrowserEntries[std::size_t(row)].file==file){const juce::ScopedValueSetter guard(suppressPresetBrowserAnnouncement,true);presetBrowser.selectRow(row);presetBrowser.scrollToEnsureRowIsOnscreen(row);break;}}
    repaint();juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe!=nullptr&&safe->presetBrowserOpen)safe->focusPresetBrowserAndAnnounce();});
}
void LR608AudioProcessorEditor::closePresetBrowser(bool focusGrid,bool restoreOriginal)
{
    if(!presetBrowserOpen)return;
    const auto root=processor.presetManager.getLibraryRoot();
    const auto pathFor=[&](const juce::File& file){return processor.presetManager.isInsideLibrary(file)?file.getRelativePathFrom(root):file.getFullPathName();};
    const auto directory=presetBrowserDirectory==root?juce::String("."):pathFor(presetBrowserDirectory);
    const auto row=presetBrowser.getSelectedRow();
    const auto selection=juce::isPositiveAndBelow(row,int(presetBrowserEntries.size()))?pathFor(presetBrowserEntries[size_t(row)].file):juce::String();
    if(restoreOriginal&&presetBrowserHasPreview&&presetBrowserOriginalPatch.isValid())processor.presetManager.restorePatchSnapshot(presetBrowserOriginalPatch);
    processor.parameters.state.setProperty(presetBrowserDirectoryState,directory,nullptr);
    processor.parameters.state.setProperty(presetBrowserRowState,std::max(0,row),nullptr);
    if(selection.isNotEmpty())processor.parameters.state.setProperty(presetBrowserSelectionState,selection,nullptr);
    else processor.parameters.state.removeProperty(presetBrowserSelectionState,nullptr);
    presetBrowserOriginalPatch={};presetBrowserPreviewFile={};presetBrowserHasPreview=false;presetDeleteConfirmationOpen=false;presetDeleteChoiceYes=false;presetDeleteFile={};presetBrowserOpen=false;for(auto*c:std::array<juce::Component*,8>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose,&presetDeleteLabel,&presetDeleteYes,&presetDeleteNo})c->setVisible(false);setMainControlsEnabled(true);refreshAfterPresetChange();repaint();
    auto* returnTarget=presetBrowserReturnFocus;presetBrowserReturnFocus=nullptr;
    selectedSlot=juce::jlimit(0,lr608::slotCount-1,presetBrowserReturnSlot);
    selectedSlotColumn=juce::jlimit(0,9,presetBrowserReturnColumn);
    slotFxPage=presetBrowserReturnFxPage;
    syncSlotBar(true,false);
    if(presetBrowserReturnWasInGrid&&!visibleCatalogIndices.empty())
        setListIndex(juce::jlimit(0,int(visibleCatalogIndices.size())-1,presetBrowserReturnGridIndex),false);
    saveUiPosition(presetBrowserReturnWasInGrid);
    if(returnTarget==nullptr||!isParentOf(returnTarget)||!returnTarget->isShowing()||!returnTarget->isEnabled())returnTarget=(focusGrid||presetBrowserReturnWasInGrid)?static_cast<juce::Component*>(&parameterSelector):&mainFocusFallback();
    requestShortcutFocus(*returnTarget);
}
void LR608AudioProcessorEditor::refreshPresetBrowser(int row)
{
    const juce::ScopedValueSetter guard(suppressPresetBrowserAnnouncement,true);
    const auto root=processor.presetManager.getLibraryRoot();
    if(!processor.presetManager.isInsideLibrary(presetBrowserDirectory)||!presetBrowserDirectory.isDirectory())
        presetBrowserDirectory=root;
    presetBrowserEntries=processor.presetManager.listDirectory(presetBrowserDirectory);
    presetBrowserBack.setEnabled(presetBrowserDirectory!=root);
    const auto label=presetBrowserDirectory==root?juce::String("LR-608"):presetBrowserDirectory.getFullPathName();
    presetBrowserPath.setText("Preset browser. "+label,juce::dontSendNotification);
    presetBrowser.updateContent();
    if(presetBrowserEntries.empty()){presetBrowser.deselectAllRows();presetBrowser.setTitle("Empty folder");}
    else {presetBrowser.selectRow(juce::jlimit(0,int(presetBrowserEntries.size())-1,row));presetBrowser.scrollToEnsureRowIsOnscreen(presetBrowser.getSelectedRow());presetBrowser.setTitle(getNameForRow(presetBrowser.getSelectedRow()));}
    selectFolderInTree(presetBrowserDirectory);
}
void LR608AudioProcessorEditor::refreshFolderTree()
{
    presetFolderTree.setRootItem(nullptr);
    presetFolderTreeRoot.reset();

    const auto root = processor.presetManager.getLibraryRoot();
    auto* rootItem = new PresetFolderTreeItem(*this, root);
    presetFolderTreeRoot.reset(rootItem);

    // Build and open the tree while it is detached: TreeView lays out its
    // rows synchronously inside setRootItem(), so the first paint already
    // shows every folder on the remembered path instead of waiting for the
    // next message-loop pass.
    rootItem->setOpen (true);

    juce::TreeViewItem* target = rootItem;
    auto relative = presetBrowserDirectory.getRelativePathFrom(root).replaceCharacter('\\', '/');
    if (relative == ".")
        relative.clear();

    for (const auto& part : juce::StringArray::fromTokens(relative, "/", ""))
    {
        juce::TreeViewItem* next = nullptr;
        for (int index = 0; index < target->getNumSubItems(); ++index)
            if (auto* child = dynamic_cast<PresetFolderTreeItem*>(target->getSubItem(index)))
                if (child->getDirectory().getFileName() == part)
                {
                    next = child;
                    break;
                }

        if (next == nullptr)
            break;

        next->setOpen (true);
        target = next;
    }

    presetFolderTree.setRootItem (rootItem);
    target->setSelected (true, true);
    presetFolderTree.scrollToKeepItemVisible (target);
}

void LR608AudioProcessorEditor::selectFolderInTree(const juce::File& folder)
{
    juce::TreeViewItem* item = presetFolderTreeRoot.get();
    if (item == nullptr)
        return;

    const auto root = processor.presetManager.getLibraryRoot();
    if (folder != root && ! folder.isAChildOf(root))
    {
        if(auto* selected=presetFolderTree.getSelectedItem(0))selected->setSelected(false,false);
        return;
    }

    auto relative = folder.getRelativePathFrom(root).replaceCharacter('\\', '/');
    if (relative == ".")
        relative.clear();

    for (const auto& part : juce::StringArray::fromTokens(relative, "/", ""))
    {
        juce::TreeViewItem* next = nullptr;
        for (int index = 0; index < item->getNumSubItems(); ++index)
        {
            auto* child = item->getSubItem(index);
            if (auto* treeItem = dynamic_cast<PresetFolderTreeItem*>(child))
                if (treeItem->getDirectory().getFileName() == part)
                {
                    next = child;
                    break;
                }
        }

        if (next == nullptr)
            break;

        item = next;
        item->setOpen(true);
    }

    item->setSelected (true, true);
    presetFolderTree.scrollToKeepItemVisible (item);
}

void LR608AudioProcessorEditor::navigatePresetFolder(const juce::File& folder)
{
    if(!presetBrowserOpen||presetSaveOpen||presetDeleteConfirmationOpen||presetOverwriteConfirmationOpen||!folder.isDirectory()||!processor.presetManager.isInsideLibrary(folder))return;
    if(folder!=presetBrowserDirectory){presetBrowserDirectory=folder;refreshPresetBrowser();}
    focusPresetBrowserAndAnnounce();
}
void LR608AudioProcessorEditor::focusPresetBrowserAndAnnounce(){if(!presetBrowserOpen)return;
    const auto row=presetBrowser.getSelectedRow();presetBrowser.setTitle(juce::isPositiveAndBelow(row,int(presetBrowserEntries.size()))?getNameForRow(row):juce::String("Empty folder"));
    juce::AccessibilityHandler::clearCurrentlyFocusedHandler();presetBrowser.grabKeyboardFocus();if(auto* h=presetBrowser.getAccessibilityHandler())h->grabFocus();
    if(presetBrowserEntries.empty())announce(presetBrowserPath.getText()+". Empty folder");else if(previewPresetBrowserRow(row))announcePresetBrowserRow(row,true);
}
void LR608AudioProcessorEditor::selectPresetBrowserRow(int row){const auto count=int(presetBrowserEntries.size());if(count<=0)return;const auto target=juce::jlimit(0,count-1,row);if(target==presetBrowser.getSelectedRow())return;presetBrowser.grabKeyboardFocus();presetBrowser.selectRow(target);presetBrowser.scrollToEnsureRowIsOnscreen(target);}
void LR608AudioProcessorEditor::announcePresetBrowserRow(int row,bool includeFolder){if(!juce::isPositiveAndBelow(row,int(presetBrowserEntries.size())))return;auto message=getNameForRow(row);presetBrowser.setTitle(message);if(includeFolder)message=presetBrowserPath.getText()+". "+message;announce(message);}
bool LR608AudioProcessorEditor::previewPresetBrowserRow(int row){if(!juce::isPositiveAndBelow(row,int(presetBrowserEntries.size())))return false;const auto&entry=presetBrowserEntries[std::size_t(row)];if(entry.isDirectory||entry.file==presetBrowserPreviewFile)return true;if(const auto result=processor.presetManager.previewPreset(entry.file);result.failed()){announce(result.getErrorMessage());return false;}presetBrowserPreviewFile=entry.file;presetBrowserHasPreview=true;refreshAfterPresetChange();return true;}
void LR608AudioProcessorEditor::activatePresetBrowserRow(int row){if(!juce::isPositiveAndBelow(row,int(presetBrowserEntries.size())))return;const auto entry=presetBrowserEntries[std::size_t(row)];if(entry.isDirectory){navigatePresetFolder(entry.file);return;}if(!previewPresetBrowserRow(row))return;if(const auto result=processor.presetManager.commitPresetPreview(entry.file);result.failed()){announce(result.getErrorMessage());return;}closePresetBrowser(true,false);announce("Preset "+entry.name);}
void LR608AudioProcessorEditor::goToParentPresetFolder()
{
    const auto root=processor.presetManager.getLibraryRoot();
    if(presetBrowserDirectory==root)return; // Silent boundary for Backspace, Left and the mouse Back button.
    const auto previous=presetBrowserDirectory;
    const auto parent=previous.getParentDirectory();
    if(!processor.presetManager.isInsideLibrary(parent))return;
    presetBrowserDirectory=parent;
    {
        const juce::ScopedValueSetter guard(suppressPresetBrowserAnnouncement,true);
        refreshPresetBrowser();
        for(int row=0;row<int(presetBrowserEntries.size());++row)
            if(presetBrowserEntries[size_t(row)].isDirectory&&presetBrowserEntries[size_t(row)].file==previous)
            {presetBrowser.selectRow(row);presetBrowser.scrollToEnsureRowIsOnscreen(row);break;}
    }
    focusPresetBrowserAndAnnounce();
}

void LR608AudioProcessorEditor::showPresetDeleteConfirmation()
{
    if(!presetBrowserOpen||presetDeleteConfirmationOpen)return;
    const auto row=presetBrowser.getSelectedRow();if(!juce::isPositiveAndBelow(row,int(presetBrowserEntries.size())))return;
    const auto&entry=presetBrowserEntries[std::size_t(row)];
    if(entry.isDirectory){announce("Folders cannot be deleted here");return;}
    if(entry.file.isAChildOf(processor.presetManager.getLibraryRoot().getChildFile("Factory"))){announce("Factory presets cannot be deleted");return;}
    presetDeleteConfirmationOpen=true;presetDeleteChoiceYes=false;presetDeleteFile=entry.file;presetDeleteRow=row;
    for(auto*c:std::array<juce::Component*,5>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose})c->setVisible(false);
    presetDeleteLabel.setText("Permanently delete preset "+entry.name+"? Yes or No",juce::dontSendNotification);
    for(auto*c:std::array<juce::Component*,3>{&presetDeleteLabel,&presetDeleteYes,&presetDeleteNo}){c->setVisible(true);c->toFront(false);}
    repaint();juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe!=nullptr&&safe->presetDeleteConfirmationOpen){safe->presetDeleteNo.grabKeyboardFocus();safe->announce(safe->presetDeleteLabel.getText()+". No selected");}});
}
void LR608AudioProcessorEditor::setPresetDeleteChoice(bool yes)
{
    if(!presetDeleteConfirmationOpen)return;presetDeleteChoiceYes=yes;(yes?presetDeleteYes:presetDeleteNo).grabKeyboardFocus();announce(yes?"Yes":"No");
}
void LR608AudioProcessorEditor::dismissPresetDeleteConfirmation()
{
    if(!presetDeleteConfirmationOpen)return;presetDeleteConfirmationOpen=false;presetDeleteChoiceYes=false;presetDeleteFile={};
    for(auto*c:std::array<juce::Component*,3>{&presetDeleteLabel,&presetDeleteYes,&presetDeleteNo})c->setVisible(false);
    for(auto*c:std::array<juce::Component*,5>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose}){c->setVisible(true);c->toFront(false);}
    repaint();requestShortcutFocus(presetBrowser);announce("Preset deletion cancelled");
}
void LR608AudioProcessorEditor::confirmPresetDelete()
{
    if(!presetDeleteConfirmationOpen||!presetDeleteChoiceYes){dismissPresetDeleteConfirmation();return;}
    const auto name=presetDeleteFile.getFileNameWithoutExtension();
    if(presetBrowserHasPreview&&presetBrowserOriginalPatch.isValid())processor.presetManager.restorePatchSnapshot(presetBrowserOriginalPatch);
    presetBrowserPreviewFile={};presetBrowserHasPreview=false;
    const auto result=processor.presetManager.deletePreset(presetDeleteFile);if(result.failed()){announce(result.getErrorMessage());return;}
    presetDeleteConfirmationOpen=false;presetDeleteChoiceYes=false;presetDeleteFile={};
    for(auto*c:std::array<juce::Component*,3>{&presetDeleteLabel,&presetDeleteYes,&presetDeleteNo})c->setVisible(false);
    for(auto*c:std::array<juce::Component*,5>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose}){c->setVisible(true);c->toFront(false);}
    refreshAfterPresetChange();refreshPresetBrowser(presetDeleteRow);repaint();focusPresetBrowserAndAnnounce();announce("Preset deleted. "+name);
}

void LR608AudioProcessorEditor::showPresetSave()
{
    if(presetSaveOpen)return;
    if(presetDeleteConfirmationOpen){announce("Finish or cancel preset deletion before saving");return;}
    if(const auto result=processor.presetManager.ensureLibraryExists();result.failed()){announce(result.getErrorMessage());return;}
    juce::String suggestedName;
    presetSaveFromBrowser=presetBrowserOpen;presetSaveReturnFile={};
    presetSaveReturnFocus=juce::Component::getCurrentlyFocusedComponent();
    if(presetSaveFromBrowser)
    {
        const auto row=presetBrowser.getSelectedRow();
        if(juce::isPositiveAndBelow(row,int(presetBrowserEntries.size()))&&!presetBrowserEntries[std::size_t(row)].isDirectory)
        {
            if(!previewPresetBrowserRow(row))return;
            suggestedName=presetBrowserEntries[std::size_t(row)].name;
        }
        for(auto*c:std::array<juce::Component*,5>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose})c->setVisible(false);
    }
    presetSaveOpen=true;presetOverwriteConfirmationOpen=false;presetOverwriteFile={};setMainControlsEnabled(false);
    for(auto*c:std::array<juce::Component*,4>{&presetSaveLabel,&presetSaveName,&presetSaveConfirm,&presetSaveCancel}){c->setVisible(true);c->toFront(false);}
    presetSaveName.setText(suggestedName,false);presetSaveName.selectAll();repaint();
    juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]
    {
        if(safe!=nullptr&&safe->presetSaveOpen&&!safe->presetOverwriteConfirmationOpen)
        {
            safe->requestShortcutFocus(safe->presetSaveName);
            safe->announce("Save preset. Preset name");
        }
    });
}
void LR608AudioProcessorEditor::closePresetSave()
{
    if(!presetSaveOpen)return;
    const auto returnToBrowser=presetSaveFromBrowser&&presetBrowserOpen;
    const auto savedFile=presetSaveReturnFile;
    presetSaveOpen=false;presetOverwriteConfirmationOpen=false;presetOverwriteFile={};presetSaveFromBrowser=false;presetSaveReturnFile={};
    for(auto*c:std::array<juce::Component*,8>{&presetSaveLabel,&presetSaveName,&presetSaveConfirm,&presetSaveCancel,&presetOverwriteLabel,&presetOverwriteYes,&presetOverwriteNo,&presetOverwriteClose})c->setVisible(false);
    if(returnToBrowser)
    {
        for(auto*c:std::array<juce::Component*,5>{&presetBrowserPath,&presetFolderTree,&presetBrowser,&presetBrowserBack,&presetBrowserClose}){c->setVisible(true);c->toFront(false);}
        if(savedFile.existsAsFile())
        {
            presetBrowserDirectory=processor.presetManager.getLibraryRoot();refreshPresetBrowser();
            for(int row=0;row<int(presetBrowserEntries.size());++row)if(presetBrowserEntries[std::size_t(row)].file==savedFile){const juce::ScopedValueSetter guard(suppressPresetBrowserAnnouncement,true);presetBrowser.selectRow(row);presetBrowser.scrollToEnsureRowIsOnscreen(row);break;}
        }
        setMainControlsEnabled(false);repaint();
        juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe!=nullptr&&safe->presetBrowserOpen)safe->focusPresetBrowserAndAnnounce();});
        return;
    }
    setMainControlsEnabled(true);repaint();
    auto* target=presetSaveReturnFocus.getComponent();presetSaveReturnFocus=nullptr;
    if(target==nullptr||!isParentOf(target)||!target->isShowing()||!target->isEnabled())target=&mainFocusFallback();
    requestShortcutFocus(*target);
}
void LR608AudioProcessorEditor::commitPresetSave(){if(presetOverwriteConfirmationOpen)return;juce::File saved;const auto result=processor.presetManager.savePreset(presetSaveName.getText(),processor.presetManager.getLibraryRoot(),saved);if(result.failed()){if(saved.existsAsFile()){showPresetOverwriteConfirmation(saved);return;}announce(result.getErrorMessage());requestShortcutFocus(presetSaveName);return;}const auto name=saved.getFileNameWithoutExtension();if(presetSaveFromBrowser){presetBrowserOriginalPatch=processor.presetManager.capturePatchSnapshot();presetBrowserPreviewFile=saved;presetBrowserHasPreview=true;presetSaveReturnFile=saved;}closePresetSave();announce("Preset saved. "+name);}
void LR608AudioProcessorEditor::showPresetOverwriteConfirmation(const juce::File&file){presetOverwriteConfirmationOpen=true;presetOverwriteFile=file;for(auto*c:std::array<juce::Component*,4>{&presetSaveLabel,&presetSaveName,&presetSaveConfirm,&presetSaveCancel})c->setVisible(false);presetOverwriteLabel.setText("Preset "+file.getFileNameWithoutExtension()+" already exists. Overwrite?",juce::dontSendNotification);for(auto*c:std::array<juce::Component*,4>{&presetOverwriteLabel,&presetOverwriteYes,&presetOverwriteNo,&presetOverwriteClose}){c->setVisible(true);c->toFront(false);}repaint();juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe!=nullptr&&safe->presetOverwriteConfirmationOpen){safe->presetOverwriteNo.grabKeyboardFocus();safe->announce(safe->presetOverwriteLabel.getText()+" No");}});}
void LR608AudioProcessorEditor::dismissPresetOverwriteConfirmation(){if(!presetOverwriteConfirmationOpen)return;presetOverwriteConfirmationOpen=false;presetOverwriteFile={};for(auto*c:std::array<juce::Component*,4>{&presetOverwriteLabel,&presetOverwriteYes,&presetOverwriteNo,&presetOverwriteClose})c->setVisible(false);for(auto*c:std::array<juce::Component*,4>{&presetSaveLabel,&presetSaveName,&presetSaveConfirm,&presetSaveCancel}){c->setVisible(true);c->toFront(false);}repaint();presetSaveName.grabKeyboardFocus();announce("Preset not overwritten. Enter another name");}
void LR608AudioProcessorEditor::confirmPresetOverwrite(){if(!presetOverwriteConfirmationOpen||!presetOverwriteFile.existsAsFile()){dismissPresetOverwriteConfirmation();return;}juce::File saved;const auto result=processor.presetManager.savePreset(presetSaveName.getText(),processor.presetManager.getLibraryRoot(),saved,true);if(result.failed()){announce(result.getErrorMessage());return;}const auto name=saved.getFileNameWithoutExtension();if(presetSaveFromBrowser){presetBrowserOriginalPatch=processor.presetManager.capturePatchSnapshot();presetBrowserPreviewFile=saved;presetBrowserHasPreview=true;presetSaveReturnFile=saved;}closePresetSave();announce("Preset overwritten. "+name);}

void LR608AudioProcessorEditor::openAbout()
{
    if(aboutOpen)return;
    aboutReturnFocus=juce::Component::getCurrentlyFocusedComponent();
    aboutOpen=true;setMainControlsEnabled(false);
    aboutInfo.setVisible(true);aboutProject.setVisible(true);aboutContact.setVisible(true);aboutClose.setVisible(true);
    aboutInfo.toFront(false);aboutProject.toFront(false);aboutContact.toFront(false);aboutClose.toFront(false);repaint();
    aboutInfo.setCaretPosition(0);juce::AccessibilityHandler::clearCurrentlyFocusedHandler();aboutInfo.grabKeyboardFocus();
    if(auto*handler=aboutInfo.getAccessibilityHandler())handler->grabFocus();
}
void LR608AudioProcessorEditor::closeAbout()
{
    if(!aboutOpen)return;aboutOpen=false;aboutInfo.setVisible(false);aboutProject.setVisible(false);aboutContact.setVisible(false);aboutClose.setVisible(false);setMainControlsEnabled(true);repaint();
    auto*target=aboutReturnFocus.getComponent();if(target==nullptr||!target->isShowing()||!target->isEnabled())target=&mainFocusFallback();aboutReturnFocus=nullptr;
    juce::AccessibilityHandler::clearCurrentlyFocusedHandler();target->grabKeyboardFocus();if(auto*handler=target->getAccessibilityHandler())handler->grabFocus();
}
void LR608AudioProcessorEditor::openProjectPage()
{
    if(juce::URL(lr608ProjectUrl).launchInDefaultBrowser())announce("Opening LR-608 GitHub project page");else announce("Cannot open the LR-608 GitHub project page");
}
void LR608AudioProcessorEditor::openContactEmail()
{
    const auto mailUrl=juce::String("mailto:")+lr608ContactEmail;if(juce::URL(mailUrl).launchInDefaultBrowser())announce("Opening email to "+juce::String(lr608ContactEmail));else announce("Cannot open the email application");
}
bool LR608AudioProcessorEditor::navigateAboutText(const juce::KeyPress&key)
{
    const auto code=key.getKeyCode();const auto mods=key.getModifiers();const bool selecting=mods.isShiftDown();const bool byWordOrDocument=mods.isCtrlDown()||mods.isCommandDown();
    if(code==juce::KeyPress::leftKey){aboutInfo.moveCaretLeft(byWordOrDocument,selecting);return true;}if(code==juce::KeyPress::rightKey){aboutInfo.moveCaretRight(byWordOrDocument,selecting);return true;}
    if(code==juce::KeyPress::upKey){if(byWordOrDocument&&selecting)aboutInfo.moveCaretToTop(true);else aboutInfo.moveCaretUp(selecting);return true;}if(code==juce::KeyPress::downKey){if(byWordOrDocument&&selecting)aboutInfo.moveCaretToEnd(true);else aboutInfo.moveCaretDown(selecting);return true;}
    if(code==juce::KeyPress::homeKey){if(byWordOrDocument)aboutInfo.moveCaretToTop(selecting);else aboutInfo.moveCaretToStartOfLine(selecting);return true;}if(code==juce::KeyPress::endKey){if(byWordOrDocument)aboutInfo.moveCaretToEnd(selecting);else aboutInfo.moveCaretToEndOfLine(selecting);return true;}
    if(code==juce::KeyPress::pageUpKey){aboutInfo.pageUp(selecting);return true;}
    if(code==juce::KeyPress::pageDownKey){aboutInfo.pageDown(selecting);return true;}

    // About is read-only, but its selection must work like a normal JUCE text field.
    // The modal editor key handler consumes events before the TextEditor does,
    // so forward Ctrl+A / Ctrl+C explicitly, as in LJuno-116 and LSampler-24.
    // On Windows a VST host may report Ctrl+letters as control characters.
    const auto lowerKeyCode = juce::CharacterFunctions::toLowerCase(
        static_cast<juce::juce_wchar>(code));
    const auto lowerTextCharacter = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
    if(byWordOrDocument && !mods.isAltDown())
    {
        if(lowerKeyCode=='a' || lowerTextCharacter=='a' || code==1 || lowerTextCharacter==1)
        {
            aboutInfo.selectAll();
            return true;
        }
        if(lowerKeyCode=='c' || lowerTextCharacter=='c' || code==3 || lowerTextCharacter==3)
        {
            aboutInfo.copyToClipboard();
            return true;
        }
    }
    return false;
}

void LR608AudioProcessorEditor::showHelpLanguageMenu(bool keyboard)
{
    if(mousePopupOpen||soundFileDialogOpen||shortcutEditor.isVisible()||aboutOpen||presetBrowserOpen||presetSaveOpen||slotNameEditorOpen||slotReportOpen)return;
    juce::PopupMenu menu;
    menu.setLookAndFeel (helpMenuLookAndFeel.get());
    menu.addSectionHeader("Help language");
    menu.addItem(1,"English");menu.addItem(2,"Italiano");menu.addItem(3,juce::String::fromUTF8("Español"));menu.addItem(4,juce::String::fromUTF8("Português"));
    menu.addItem(5,juce::String::fromUTF8("Français"));menu.addItem(6,juce::String::fromUTF8("Русский"));menu.addItem(7,juce::String::fromUTF8("中文"));menu.addItem(8,juce::String::fromUTF8("日本語"));

    menu.addSeparator();menu.addItem(9,"About");
    auto* current=juce::Component::getCurrentlyFocusedComponent();
    if(current==nullptr||!isParentOf(current)||!current->isShowing())current=&mainFocusFallback();
    mousePopupOpen=true;syncMidiShortcutMode();
    showCommandMenu("Help",menu,help.isShowing() ? static_cast<juce::Component*>(&help) : current,keyboard,[safe=juce::Component::SafePointer(this), returnFocus=juce::Component::SafePointer<juce::Component>(current)](int result)
    {
        if(safe==nullptr)return;
        safe->mousePopupOpen=false;safe->syncMidiShortcutMode();
        if(result==9){safe->restoreMenuFocus(returnFocus.getComponent());safe->openAbout();if(safe->aboutOpen && returnFocus!=nullptr)safe->aboutReturnFocus=returnFocus;return;}
        if(result==0){juce::Timer::callAfterDelay(50,[safe,returnFocus]{if(safe!=nullptr){auto* target=returnFocus.getComponent();if(target==nullptr||!target->isShowing()||!target->isEnabled())target=&safe->mainFocusFallback();safe->requestShortcutFocus(*target);}});return;}
        static constexpr const char*codes[]{"en","it","es","pt","fr","ru","zh","ja"};
        if(juce::isPositiveAndBelow(result-1,int(std::size(codes))))safe->openHelp(codes[result-1]);
    });
}

void LR608AudioProcessorEditor::openHelp(const juce::String&languageCode)
{
    int size=0;const auto*data=BinaryData::getNamedResource("LR608Help_html",size);
    if(data==nullptr||size<=0){announce("Help file unavailable");return;}
    const juce::StringArray supported{"en","it","es","pt","fr","ru","zh","ja"};
    const auto language=supported.contains(languageCode)?languageCode:"en";
    auto html=juce::String::fromUTF8(data,size).replace("const requestedLanguage='en';","const requestedLanguage='"+language+"';");
    const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("LR-608 Help");
    if(folder.createDirectory().failed()){announce("Cannot create help folder");return;}
    const auto file=folder.getChildFile("LR-608 Help "+language+".html");
    if(!file.replaceWithText(html,false,false,"\n")){announce("Cannot write help file");return;}
    if(!file.startAsProcess())announce("Cannot open help in the default browser");
}

int LR608AudioProcessorEditor::getNumRows(){return int(presetBrowserEntries.size());}
void LR608AudioProcessorEditor::paintListBoxItem(int row,juce::Graphics&g,int width,int height,bool selected){if(!juce::isPositiveAndBelow(row,int(presetBrowserEntries.size())))return;if(selected)g.fillAll(foreground);g.setColour(selected?background:foreground);g.setFont(juce::FontOptions(16.0f,juce::Font::bold));g.drawText(getNameForRow(row),8,0,width-16,height,juce::Justification::centredLeft,true);}
juce::String LR608AudioProcessorEditor::getNameForRow(int row){if(!juce::isPositiveAndBelow(row,int(presetBrowserEntries.size())))return {};const auto&entry=presetBrowserEntries[std::size_t(row)];return juce::String(row+1)+". "+(entry.isDirectory?"Folder ":"")+entry.name;}
void LR608AudioProcessorEditor::selectedRowsChanged(int row){if(!presetBrowserOpen||suppressPresetBrowserAnnouncement)return;presetBrowser.setTitle(getNameForRow(row));if(previewPresetBrowserRow(row)&&presetBrowser.hasKeyboardFocus(true))announcePresetBrowserRow(row,false);}
void LR608AudioProcessorEditor::returnKeyPressed(int row){activatePresetBrowserRow(row);}

void LR608AudioProcessorEditor::handleContextualParameterChange (juce::StringRef id)
{
    if (id == juce::StringRef ("slider247"))
    {
        const auto switched = processor.kickEngineBanks.switchTo (juce::roundToInt (
            processor.parameters.getRawParameterValue ("slider247")->load()));
        if (! switched) return;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (this)]
        {
            if (safe == nullptr) return;
            const auto selected = safe->parameterSelector.getSelectedItemIndex();
            safe->updateParameterList();
            safe->setListIndex (selected);
        });
    }
    else if (lr608::KickEngineBanks::ownsParameter (id))
        processor.kickEngineBanks.captureCurrent();
    else if (id == juce::StringRef ("slider248") || id == juce::StringRef ("slider198"))
    {
        const auto slot = id == juce::StringRef ("slider248") ? 0 : 1;
        const auto* selector = slot == 0 ? "slider248" : "slider198";
        const auto switched = processor.snareEngineBanks.switchTo (slot, juce::roundToInt (
            processor.parameters.getRawParameterValue (selector)->load()));
        if (! switched) return;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (this)]
        {
            if (safe == nullptr) return;
            const auto selected = safe->parameterSelector.getSelectedItemIndex();
            safe->updateParameterList();
            safe->setListIndex (selected);
        });
    }
    else if (lr608::SnareEngineBanks::ownsParameter (0, id))
        processor.snareEngineBanks.captureCurrent (0);
    else if (lr608::SnareEngineBanks::ownsParameter (1, id))
        processor.snareEngineBanks.captureCurrent (1);
    else if (id == juce::StringRef ("slider207") || id == juce::StringRef ("slider209"))
    {
        const auto changed = id == juce::StringRef ("slider207")
            ? processor.clapRimEngineBanks.switchClap (juce::roundToInt (processor.parameters.getRawParameterValue ("slider207")->load()))
            : processor.clapRimEngineBanks.switchRim (juce::roundToInt (processor.parameters.getRawParameterValue ("slider209")->load()));
        if (! changed) return;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (this)]
        {
            if (safe == nullptr) return;
            const auto selected = safe->parameterSelector.getSelectedItemIndex();
            safe->updateParameterList(); safe->setListIndex (selected);
        });
    }
    else if (lr608::ClapRimEngineBanks::ownsClap (id)) processor.clapRimEngineBanks.captureClap();
    else if (lr608::ClapRimEngineBanks::ownsRim (id)) processor.clapRimEngineBanks.captureRim();
    else if (id == juce::StringRef ("slider219"))
    {
        const auto changed=processor.tomEngineBanks.switchTo(juce::roundToInt(processor.parameters.getRawParameterValue("slider219")->load()));
        if(!changed)return;
        juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe==nullptr)return;const auto selected=safe->parameterSelector.getSelectedItemIndex();safe->updateParameterList();safe->setListIndex(selected);});
    }
    else if (lr608::TomEngineBanks::ownsParameter(id)) processor.tomEngineBanks.captureCurrent();
    else if(id==juce::StringRef("slider217")||id==juce::StringRef("slider214"))
    {
        const auto changed=id==juce::StringRef("slider217")?processor.hatCymbalEngineBanks.switchHat(juce::roundToInt(processor.parameters.getRawParameterValue("slider217")->load())):processor.hatCymbalEngineBanks.switchCymbal(juce::roundToInt(processor.parameters.getRawParameterValue("slider214")->load()));
        if(!changed)return;juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe==nullptr)return;const auto selected=safe->parameterSelector.getSelectedItemIndex();safe->updateParameterList();safe->setListIndex(selected);});
    }
    else if(lr608::HatCymbalEngineBanks::ownsHat(id))processor.hatCymbalEngineBanks.captureHat();
    else if(lr608::HatCymbalEngineBanks::ownsCymbal(id))processor.hatCymbalEngineBanks.captureCymbal();
    else if(id==juce::StringRef("slider216"))
    {
        const auto changed=processor.maracasEngineBanks.switchTo(juce::roundToInt(processor.parameters.getRawParameterValue("slider216")->load()));
        if(!changed)return;juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe==nullptr)return;const auto selected=safe->parameterSelector.getSelectedItemIndex();safe->updateParameterList();safe->setListIndex(selected);});
    }
    else if(lr608::MaracasEngineBanks::ownsParameter(id))processor.maracasEngineBanks.captureCurrent();
    else if(id==juce::StringRef("slider215"))
    {
        const auto changed=processor.cowbellEngineBanks.switchTo(juce::roundToInt(processor.parameters.getRawParameterValue("slider215")->load()));
        if(!changed)return;juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe==nullptr)return;const auto selected=safe->parameterSelector.getSelectedItemIndex();safe->updateParameterList();safe->setListIndex(selected);});
    }
    else if(lr608::CowbellEngineBanks::ownsParameter(id))processor.cowbellEngineBanks.captureCurrent();
    else if(id==juce::StringRef("slider199"))
    {
        const auto changed=processor.zapEngineBanks.switchTo(juce::roundToInt(processor.parameters.getRawParameterValue("slider199")->load()));
        if(!changed)return;juce::MessageManager::callAsync([safe=juce::Component::SafePointer(this)]{if(safe==nullptr)return;const auto selected=safe->parameterSelector.getSelectedItemIndex();safe->updateParameterList();safe->setListIndex(selected);});
    }
    else if(lr608::ZapEngineBanks::ownsParameter(id))processor.zapEngineBanks.captureCurrent();
}

void LR608AudioProcessorEditor::resetSelected()
{
    const auto item = parameterSelector.getSelectedItemIndex();
    if (item < 0) return;
    const auto catalog=visibleCatalogIndices[item];
    const auto& descriptor = lr608::generated::parameters[catalog];
    if (auto* parameter = processor.parameters.getParameter (descriptor.id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (
            static_cast<float> (juce::jlimit (descriptor.minimum, descriptor.maximum,
                                              descriptor.defaultValue))));
        parameter->endChangeGesture();
        handleContextualParameterChange (descriptor.id);
        updateParameterLabel();
        announce ("Reset. " + parameter->getCurrentValueAsText());
    }
}

void LR608AudioProcessorEditor::initializeAll()
{
    attachment.reset();
    for (const auto& descriptor : lr608::generated::parameters)
        if (auto* parameter = processor.parameters.getParameter (descriptor.id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (
                static_cast<float> (juce::jlimit (descriptor.minimum, descriptor.maximum,
                                                  descriptor.defaultValue))));
    for(int slot=0;slot<lr608::slotCount;++slot)
    {
        processor.setSlotEngine(slot,lr608::defaultSlotEngine(slot));
        processor.setSlotReservedLayer(slot,false);
        processor.setSlotOutput(slot,0);
        processor.setSlotName(slot,{});
        if(auto*p=processor.parameters.getParameter(lr608::slotNoteId(slot)))p->setValueNotifyingHost(p->convertTo0to1(float(lr608::defaultSlotNote(slot))));
        if(auto*p=processor.parameters.getParameter(lr608::slotChokeTriggerId(slot)))p->setValueNotifyingHost(0);
        if(auto*p=processor.parameters.getParameter(lr608::slotChokeTargetId(slot)))p->setValueNotifyingHost(0);
        if(auto*p=processor.parameters.getParameter(lr608::slotRollDivisionId(slot)))p->setValueNotifyingHost(0);
        if(auto*p=processor.parameters.getParameter(lr608::slotRollShuffleId(slot)))p->setValueNotifyingHost(0);
        if(auto*p=processor.parameters.getParameter(lr608::slotRollReductionId(slot)))p->setValueNotifyingHost(p->convertTo0to1(1.2f));
    }
    processor.kickEngineBanks.resetFromCurrentState();
    processor.snareEngineBanks.resetFromCurrentState();
    processor.clapRimEngineBanks.resetFromCurrentState();
    processor.tomEngineBanks.resetToFactory();
    processor.hatCymbalEngineBanks.resetToFactory();
    processor.maracasEngineBanks.resetToFactory();
    processor.cowbellEngineBanks.resetToFactory();
    processor.zapEngineBanks.resetToFactory();
    refreshSlotNames();syncSlotBar(true);selectParameter();
    updateParameterLabel();
    announce ("LR-608 initialized");
}

void LR608AudioProcessorEditor::clearAllSlots()
{
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    const auto wasInGrid = focused == &parameterSelector || focused == &parameterValue
                        || (focused != nullptr && parameterValue.isParentOf (focused));
    attachment.reset();
    int cleared = 0;
    const auto setOff = [this] (const juce::String& id)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (0.0f));
    };

    for (int slot = 0; slot < lr608::slotCount; ++slot)
    {
        if (processor.isSlotLayerAllocated (slot))
            ++cleared;

        processor.setSlotEngine (slot, lr608::offEngineIndex);
        processor.setSlotReservedLayer (slot, false);
        processor.setSlotOutput (slot, 0);
        processor.setSlotName (slot, {});
        setOff (lr608::slotChokeTriggerId (slot));
        setOff (lr608::slotChokeTargetId (slot));
        rememberedGridIndices[slot] = 0;
        processor.setSlotGridPosition (slot, 0);
    }

    midiEditingNote = -1;
    midiCycleSlots.fill (-1);
    refreshSlotNames();
    syncSlotBar (true);
    saveUiPosition (wasInGrid);
    announce ("Clear Slots. "
              + (cleared == 0 ? juce::String ("All 128 Slots were already empty")
                              : juce::String (cleared) + (cleared == 1 ? " Slot cleared" : " Slots cleared")));
}

juce::String LR608AudioProcessorEditor::themeKey() const
{
    if (globalOpen) return "Global";
    const auto engine = engineSelector.getSelectedId() - 1;
    if (!juce::isPositiveAndBelow(engine, lr608::offEngineIndex)) return {};
    return juce::String(lr608::slotEngines[engine].name) + (slotFxPage ? "/FX" : "/Sound");
}

void LR608AudioProcessorEditor::refreshTheme()
{
    activeThemeKey = themeKey();
    keyboardTheme = activeThemeKey.isNotEmpty() && lr608::engineTheme::load(activeThemeKey);
    repaint();
}

void LR608AudioProcessorEditor::toggleKeyboardTheme()
{
    refreshTheme();
    if (activeThemeKey.isEmpty()) return;
    if (!lr608::engineTheme::save(activeThemeKey, !keyboardTheme)) { announce("Could not save Keyboard theme"); return; }
    keyboardTheme = !keyboardTheme;
    parameterSearch.reset();
    announce(keyboardTheme ? "Keyboard" : "Standard");
    repaint();
}

void LR608AudioProcessorEditor::refreshShortcutHints()
{
    const auto hint = [this](const char* id) {
        auto text=shortcutSettings.hint(id);
        const int row=lr608::shortcuts::indexOf(id);
        if(shortcutSettings.enabled && row>=0 && shortcutSettings.getMidi(row).kind!=lr608::midiCommands::none)
            text+=(text.isEmpty()?juce::String():juce::String(", "))+"MIDI: "+lr608::shortcuts::midiName(shortcutSettings.getMidi(row));
        return text;
    };
    slotGridSelector.setDescription(hint("slotGrid"));
    reset.setDescription(hint("reset"));
    initialize.setDescription(hint("initialize"));
    clearSlots.setDescription(hint("clear"));
    previousPreset.setDescription(hint("previousPreset"));
    nextPreset.setDescription(hint("nextPreset"));
    loadPreset.setDescription(hint("browser"));
    savePreset.setDescription(hint("save"));
    help.setDescription(hint("help"));
    auto valueHint = hint("value");
    if (const auto numericHint = hint("numeric"); numericHint.isNotEmpty())
        valueHint += (valueHint.isEmpty() ? juce::String() : juce::String(", ")) + "Edit " + numericHint;
    parameterValue.setDescription(valueHint);
    updateSlotValueLabel();
    repaint();
}

void LR608AudioProcessorEditor::openShortcutEditor()
{
    if (shortcutEditor.isVisible() || aboutOpen || presetBrowserOpen || presetSaveOpen || slotNameEditorOpen || slotReportOpen) return;
    shortcutReturnFocus=juce::Component::getCurrentlyFocusedComponent();
    pendingShortcutFocusTarget = nullptr;
    cancelPendingUpdate();
    parameterValue.hideTextBox(false);
    shortcutSettings = lr608::shortcuts::Settings::load();
    shortcutSettings.publishMidi(processor.midiCommandRouter);
    setMainControlsEnabled(false);
    shortcutEditor.open(shortcutSettings);
    syncMidiShortcutMode(true);
    repaint();
}

void LR608AudioProcessorEditor::closeShortcutEditor()
{
    shortcutEditor.setVisible(false);
    syncMidiShortcutMode(true);
    setMainControlsEnabled(true);
    parameterValue.setEnabled(!visibleCatalogIndices.empty());
    reset.setEnabled(!visibleCatalogIndices.empty());
    refreshShortcutHints();
    auto* target=shortcutReturnFocus.getComponent();shortcutReturnFocus=nullptr;
    if(target==nullptr||!isParentOf(target)||!target->isShowing()||!target->isEnabled())target=&mainFocusFallback();
    requestShortcutFocus(*target);
}

unsigned LR608AudioProcessorEditor::midiShortcutScope() const
{
    if (!isShowing() || soundFileDialogOpen || mouseInteractionActive()) return 0;
    if (shortcutEditor.isVisible()) return shortcutEditor.isMidiLearning() ? lr608::midiCommands::learn : 0;
    if (!shortcutSettings.enabled || juce::Component::getCurrentlyModalComponent() != nullptr || aboutOpen || presetBrowserOpen
        || presetSaveOpen || presetDeleteConfirmationOpen || presetOverwriteConfirmationOpen
        || slotNameEditorOpen || slotReportOpen) return 0;
    return 1;
}
void LR608AudioProcessorEditor::syncMidiShortcutMode(bool force)
{
    processor.midiCommandRouter.setMode(midiShortcutScope(),force);
}
void LR608AudioProcessorEditor::drainMidiShortcuts()
{
    auto& router=processor.midiCommandRouter;
    syncMidiShortcutMode();
    lr608::midiCommands::Action action;
    for(int count=0;count<32 && router.pop(action);++count)
    {
        if(action.token!=router.token())continue;
        if(action.row<0)shortcutEditor.acceptMidi(action.event);
        else dispatchMidiShortcut(action.row);
        syncMidiShortcutMode();
    }
}
void LR608AudioProcessorEditor::dispatchMidiShortcut(int row)
{
    using namespace lr608::shortcuts;
    if(midiShortcutScope()!=1 || !juce::isPositiveAndBelow(row,int(definitions.size())))return;
    const auto& d=definitions[static_cast<size_t>(row)];
    const auto id=juce::String(d.id);
    if(id=="editShortcuts"){openShortcutEditor();return;}
    auto* focused=juce::Component::getCurrentlyFocusedComponent();
    if(focused==nullptr || !isParentOf(focused)) focused=&parameterSelector;
    if(dynamic_cast<juce::TextEditor*>(focused)!=nullptr && parameterValue.isParentOf(focused)) focused=&parameterValue;
    if(id=="theme")themeKeyDown=false;
    dispatchShortcutKey(toKey(d.original),focused,d.id);
    if(id=="theme")themeKeyDown=false;
}
bool LR608AudioProcessorEditor::keyPressed(const juce::KeyPress& key,juce::Component* source)
{
    // A clicked knob value has its own temporary numeric editor. Its native
    // Enter, Escape, clipboard and text input must not reach grid shortcuts.
    if (source != nullptr && knobGrid != nullptr && knobGrid->isParentOf(source)
        && dynamic_cast<juce::TextEditor*>(source) != nullptr)
        return false;
    return dispatchShortcutKey(key,source,nullptr);
}
bool LR608AudioProcessorEditor::dispatchShortcutKey (const juce::KeyPress& key,
                                             juce::Component* source, const char* forcedID)
{
    if(accessibleMenu.isVisible()) return accessibleMenu.handleKey(key);
    if(soundFileDialogOpen)return false;
    if (shortcutEditor.isVisible()) return source == nullptr || !shortcutEditor.isParentOf(source);
    const auto chord = lr608::shortcuts::fromKey(key);
    const auto is = [this, chord, forcedID](const char* id) { return forcedID!=nullptr ? juce::String(forcedID)==id : shortcutSettings.matches(id, chord); };
    const auto code = key.getKeyCode();
    const auto alt = key.getModifiers().isAltDown();
    const auto ctrl = key.getModifiers().isCtrlDown()||key.getModifiers().isCommandDown();
    const auto character = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    const auto slotBarSource=source==&slotGridSelector;
    const auto searchKey=lr608ParameterSearchCharacter(key);
    if (source != &parameterSelector || searchKey == 0)parameterSearch.reset();
    if (!slotBarSource || searchKey == 0)slotParameterSearch.reset();
    if(aboutOpen)
    {
        const auto mods=key.getModifiers();
        if(code==juce::KeyPress::escapeKey||(mods.isAltDown()&&!mods.isCtrlDown()&&character=='c')){closeAbout();return true;}
        if(code==juce::KeyPress::tabKey)
        {
            const bool backwards=mods.isShiftDown();juce::Component*target=nullptr;
            if(!backwards){if(source==&aboutInfo)target=&aboutProject;else if(source==&aboutProject)target=&aboutContact;else if(source==&aboutContact)target=&aboutClose;else target=&aboutInfo;}
            else{if(source==&aboutInfo)target=&aboutClose;else if(source==&aboutClose)target=&aboutContact;else if(source==&aboutContact)target=&aboutProject;else target=&aboutInfo;}
            target->grabKeyboardFocus();if(auto*handler=target->getAccessibilityHandler())handler->grabFocus();return true;
        }
        if(source==&aboutInfo&&navigateAboutText(key))return true;
        if(code==juce::KeyPress::returnKey&&source==&aboutInfo){closeAbout();return true;}
        if(code==juce::KeyPress::returnKey||key.getTextCharacter()==' '){if(source==&aboutProject){openProjectPage();return true;}if(source==&aboutContact){openContactEmail();return true;}if(source==&aboutClose){closeAbout();return true;}}
        return true;
    }
    if(slotReportOpen)
    {
        if(code==juce::KeyPress::escapeKey||is("report")){closeSlotReport();return true;}
        if(code==juce::KeyPress::returnKey)
        {
            if(slotReportFilled.hasKeyboardFocus(true)){activateSlotReportEntry(true,slotReportFilled.getSelectedRow());return true;}
            if(slotReportEmpty.hasKeyboardFocus(true)){activateSlotReportEntry(false,slotReportEmpty.getSelectedRow());return true;}
        }
        return false;
    }
    if(slotNameEditorOpen){if(code==juce::KeyPress::escapeKey){closeSlotNameEditor();return true;}if(code==juce::KeyPress::returnKey){commitSlotName();return true;}return false;}
    if(is("rename")&&(source==&slotGridSelector && selectedSlotColumn==0)){showSlotNameEditor();return true;}
    if(presetDeleteConfirmationOpen)
    {
        if(code==juce::KeyPress::escapeKey){dismissPresetDeleteConfirmation();return true;}
        if(character=='y'){setPresetDeleteChoice(true);return true;}
        if(character=='n'){setPresetDeleteChoice(false);return true;}
        if(code==juce::KeyPress::leftKey||code==juce::KeyPress::upKey){setPresetDeleteChoice(true);return true;}
        if(code==juce::KeyPress::rightKey||code==juce::KeyPress::downKey){setPresetDeleteChoice(false);return true;}
        if(code==juce::KeyPress::returnKey){if(presetDeleteChoiceYes)confirmPresetDelete();else dismissPresetDeleteConfirmation();return true;}
        return false;
    }
    if(presetOverwriteConfirmationOpen){if(code==juce::KeyPress::escapeKey){dismissPresetOverwriteConfirmation();return true;}return false;}
    if(presetSaveOpen){if(alt&&character=='c'){closePresetSave();return true;}if(code==juce::KeyPress::escapeKey){closePresetSave();return true;}if(code==juce::KeyPress::returnKey){commitPresetSave();return true;}return false;}
    if(presetBrowserOpen)
    {
        const auto count=int(presetBrowserEntries.size());
        if((alt&&character=='c')||is("browser")){closePresetBrowser();return true;}
        if(code==juce::KeyPress::escapeKey){closePresetBrowser();return true;}
        if(code==juce::KeyPress::returnKey){activatePresetBrowserRow(presetBrowser.getSelectedRow());return true;}
        if(!alt&&!ctrl&&(code==juce::KeyPress::backspaceKey||code==juce::KeyPress::leftKey)){goToParentPresetFolder();return true;}
        if(!alt&&!ctrl&&code==juce::KeyPress::rightKey){const auto row=presetBrowser.getSelectedRow();if(juce::isPositiveAndBelow(row,count)&&presetBrowserEntries[size_t(row)].isDirectory)activatePresetBrowserRow(row);return true;}
        if(!alt&&!ctrl&&code==juce::KeyPress::deleteKey){showPresetDeleteConfirmation();return true;}
        if(count>0&&code==juce::KeyPress::upKey){selectPresetBrowserRow(presetBrowser.getSelectedRow()-1);return true;}
        if(count>0&&code==juce::KeyPress::downKey){selectPresetBrowserRow(presetBrowser.getSelectedRow()+1);return true;}
        if(count>0&&code==juce::KeyPress::pageUpKey){selectPresetBrowserRow(presetBrowser.getSelectedRow()-10);return true;}
        if(count>0&&code==juce::KeyPress::pageDownKey){selectPresetBrowserRow(presetBrowser.getSelectedRow()+10);return true;}
        if(count>0&&code==juce::KeyPress::homeKey){selectPresetBrowserRow(0);return true;}
        if(count>0&&code==juce::KeyPress::endKey){selectPresetBrowserRow(count-1);return true;}
        // In the preset browser, unmodified letters/numbers are reserved for
        // fast selection.  All other plug-in shortcuts (Alt+L, Alt+D, Alt+N,
        // Alt+P, Alt+B, Alt+S, etc.) are swallowed until the browser closes.
        if(count>0&&!alt&&!ctrl&&juce::CharacterFunctions::isLetterOrDigit(character))
        {
            const auto current=presetBrowser.getSelectedRow();
            for(int offset=1;offset<=count;++offset)
            {
                const auto row=(std::max(0,current)+offset)%count;
                auto name=presetBrowserEntries[std::size_t(row)].name.trimStart();
                // Factory files may have a numeric ordering prefix such as
                // "014 - simons".  Letters should still jump by the actual
                // preset/folder name, while number keys can target the prefix.
                auto matchName=name;
                if(juce::CharacterFunctions::isLetter(character))
                {
                    int pos=0;
                    while(pos<matchName.length()&&(juce::CharacterFunctions::isDigit(matchName[pos])||juce::CharacterFunctions::isWhitespace(matchName[pos])||matchName[pos]=='-'||matchName[pos]=='_'||matchName[pos]=='.'))++pos;
                    matchName=matchName.substring(pos).trimStart();
                }
                if(matchName.isNotEmpty()&&juce::CharacterFunctions::toLowerCase(matchName[0])==character){selectPresetBrowserRow(row);break;}
            }
            return true;
        }
        return true;
    }
    // Alt+T auditions only the currently selected Slot at MIDI velocity 115.
    // Playback is queued safely for the audio thread; focus and selection stay
    // unchanged, and there is deliberately no screen-reader announcement.
    // Keep native typing, selection and clipboard editing in the numeric field.
    const bool numericSource = source != nullptr && dynamic_cast<juce::TextEditor*>(source) != nullptr && parameterValue.isParentOf(source);
    if (numericSource && chord.mods == lr608::shortcuts::ctrl
        && (chord.code == 'A' || chord.code == 'C' || chord.code == 'X' || chord.code == 'V' || chord.code == 'Z' || chord.code == 'Y')) return false;
    if (numericSource && !alt && (ctrl || chord.mods == 0 || chord.mods == lr608::shortcuts::shift)
        && (code == juce::KeyPress::backspaceKey || code == juce::KeyPress::deleteKey || code == juce::KeyPress::leftKey
            || code == juce::KeyPress::rightKey || code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey)) return false;
    if (is("theme"))
    {
        if (!themeKeyDown)
        {
            themeKeyDown = true;
            if (source == &parameterSelector || source == &parameterValue || numericSource) toggleKeyboardTheme();
            else announce("Select the engine parameter grid first");
        }
        return true;
    }
    if (is("audition"))
    {
        processor.requestSlotAudition(selectedSlot);
        return true;
    }
    if (is("moreRows"))
    {
        adjustGridRows (1);
        return true;
    }
    if (is("fewerRows"))
    {
        adjustGridRows (-1);
        return true;
    }
    // Ctrl+Shift+A: Windows JUCE maps Command to Ctrl, so checking
    // !isCommandDown() here would permanently disable this shortcut.
    // ComboBox/Slider/Button subclasses also forward the chord directly.
    // Only parameter grids/Value controls are valid; no popups or focus changes.
    if (is("automation"))
    {
        const bool inSlot = source == &slotGridSelector || source == &slotValue;
        const bool inGrid = source == &parameterSelector || source == &parameterValue;
        if (inSlot || inGrid)
        {
            auto* param = inSlot ? selectedSlotAutomationParameter() : selectedGridAutomationParameter();
            if (param == nullptr)
            {
                lr608::announceToActiveScreenReader(source != nullptr ? *source : static_cast<juce::Component&>(status),
                    "No automatable parameter selected");
                return true;
            }
            if (toggleHostAutomationEnvelope(param, source)) return true;
            lr608::announceToActiveScreenReader(source != nullptr ? *source : static_cast<juce::Component&>(status),
                "Direct automation toggle unavailable. Last touched: " + param->getName(160));
            // Match LSampler's last-touched fallback without changing its value.
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->getValue());
            param->endChangeGesture();
            return true;
        }
    }
    if(forcedID==nullptr && code==juce::KeyPress::F10Key && chord.mods==lr608::shortcuts::shift && shortcutSettings.assigned(chord)<0
        && (source==&parameterSelector || source==&parameterValue) && selectedGridAutomationParameter()!=nullptr)
    {
        juce::PopupMenu menu;
        menu.addItem(1,"Reset to default");menu.addSeparator();menu.addItem(2,"Set to minimum");menu.addItem(3,"Set to maximum");
        menu.addSeparator();menu.addItem(4,"Copy value");menu.addSeparator();menu.addItem(5,"Toggle automation envelope");
        const auto slot=selectedSlot;const auto page=slotFxPage;const auto global=globalOpen;
        const auto index=parameterSelector.getSelectedItemIndex();
        showCommandMenu("Parameter",menu,&parameterSelector,true,[safe=juce::Component::SafePointer(this),slot,page,global,index](int id)
        {
            if(safe==nullptr||safe->selectedSlot!=slot||safe->slotFxPage!=page||safe->globalOpen!=global||safe->parameterSelector.getSelectedItemIndex()!=index)return;
            if(id==1)safe->resetSelected();else if(id==2||id==3)safe->setValueBoundary(id==3);
            else if(id==4)safe->copyParameterValue(&safe->parameterSelector);
            else if(id==5){if(!safe->toggleHostAutomationEnvelope(safe->selectedGridAutomationParameter(),&safe->parameterSelector))safe->announce("Direct automation toggle unavailable");}
        });
        return true;
    }
    if(is("soundLayerFiles") || (forcedID == nullptr && chord == lr608::shortcuts::Chord{'F', lr608::shortcuts::alt | lr608::shortcuts::shift})){showFileMenu(true);return true;}
    if(is("actionsMenu")){showMouseActions(true);return true;}
    if(is("saveSoundFile")){chooseSoundLayerFile(false,true);return true;}
    if(is("loadSoundFile")){chooseSoundLayerFile(false,false);return true;}
    if(is("saveLayerFile")){chooseSoundLayerFile(true,true);return true;}
    if(is("loadLayerFile")){chooseSoundLayerFile(true,false);return true;}
    if(is("resetSoundPreset")){resetSoundToBaseline();return true;}
    if(is("copyParameterValue")){copyParameterValue();return true;}
    if(is("editShortcuts")){openShortcutEditor();return true;}
    if(is("midiMode")){toggleMidiKeyboardMode();return true;}
    if(is("browser")){togglePresetBrowser();return true;}
    if(is("save")){showPresetSave();return true;}
    if(is("soundFx")&&!globalOpen){toggleSlotParameterPage();return true;}
    if(is("report")){if(globalOpen)announce("Slot report is available in the Slot area");else handleSlotReportShortcut();return true;}
    // Deletion shortcuts, from narrowest to widest scope:
    // Alt+Delete: one selected layer (MIDI editing required).
    // Alt+Shift+Delete: every layer of the captured MIDI note (MIDI editing required).
    // Ctrl+Alt+Shift+Delete: the same Clear All Slots operation as the button.
    // Test the complete modifier combination first to avoid accidental
    // fallthrough from the global clear to a smaller delete operation.
    if(is("clear")&&!globalOpen){clearAllSlots();return true;}
    if(is("deleteNote")&&!globalOpen){clearMidiKey();return true;}
    if(is("deleteLayer")&&!globalOpen){clearCurrentMidiLayer();return true;}
    if(is("copy") || is("copyAlt")){copyMidiKey(false);return true;}
    if(is("cut") || is("cutAlt")){copyMidiKey(true);return true;}
    if(is("paste") || is("pasteAlt")){pasteMidiKey();return true;}
    if(is("reset") && (source==&parameterSelector || source==&parameterValue)) { resetSelected(); return true; }
    if(is("initialize")&&!globalOpen){initializeAll();return true;}
    if(is("value"))
    {
        if(slotBarSource||source==&slotValue)focusSlotValueAndAnnounce();
        else focusValueAndAnnounce();
        return true;
    }
    if(is("global")){if(globalOpen)closeGlobal(false);else openGlobal();return true;}
    if(globalOpen&&code==juce::KeyPress::escapeKey)
    {
        closeGlobal(false); // preserve the old Global-cancel semantics
        return false; // let REAPER close the FX window
    }
    if(globalOpen&&code==juce::KeyPress::returnKey){closeGlobal(true);return true;}
    // Escape belongs to REAPER's FX-window handling, not Alt+D or Alt+L.
    // Do not redirect focus to another JUCE control or swallow the key.
    if(code==juce::KeyPress::escapeKey && !globalOpen)
        return false;
    const auto shift=key.getModifiers().isShiftDown();
    if(code==juce::KeyPress::tabKey && !alt && !ctrl)
    {
        if(globalOpen) requestShortcutFocus(parameterSelector);
        else if(source==&slotGridSelector || source==&slotValue || slotGridSelector.hasKeyboardFocus(true))
            requestShortcutFocus(parameterSelector);
        else if(source==&parameterSelector || source==&parameterValue || numericSource || parameterSelector.hasKeyboardFocus(true) || parameterValue.hasKeyboardFocus(true))
            focusSlotColumn(selectedSlotColumn);
        else requestShortcutFocus(mainFocusFallback());
        return true;
    }
    {
        if (is("nextPreset"))
        { changePreset (1); return true; }
        if (is("previousPreset"))
        { changePreset (-1); return true; }
        if (is("previousSlot"))
        {
            selectedSlotColumn=0;
            if(selectedSlot>0)
            {
                slotSelector.setSelectedId(selectedSlot,juce::sendNotificationSync);
                auto message="Slot, "+slotDisplayName(selectedSlot);
                const auto location=currentFocusValueAnnouncement();
                if(location.isNotEmpty()&&location!=message)message+=", "+location;
                announce(message);
            }
            return true;
        }
        if (is("nextSlot"))
        {
            selectedSlotColumn=0;
            if(selectedSlot<lr608::slotCount-1)
            {
                slotSelector.setSelectedId(selectedSlot+2,juce::sendNotificationSync);
                auto message="Slot, "+slotDisplayName(selectedSlot);
                const auto location=currentFocusValueAnnouncement();
                if(location.isNotEmpty()&&location!=message)message+=", "+location;
                announce(message);
            }
            return true;
        }
        if (is("slotGrid") && !globalOpen) { focusSlotColumn(selectedSlotColumn); return true; }
        if (is("grid")) {if(!globalOpen)saveUiPosition(true);if(parameterSelector.hasKeyboardFocus(true))announceGridEntry();else requestShortcutFocus(parameterSelector); return true; }
        if (is("numeric"))
        {
            if(slotBarSource||source==&slotValue){announce("Slot Value has no numeric editor");return true;}
            parameterValue.showTextBox();return true;
        }
        if (is("about")) { openAbout(); return true; }
        if (is("help")) { showHelpLanguageMenu(true); return true; }
        // Value commands act on the engine grid only, never on a text field.
        if (source == &parameterSelector)
        {
            using namespace lr608::parameterKeyboard;
            const int current = parameterSelector.getSelectedItemIndex();
            const int count = static_cast<int>(visibleCatalogIndices.size());
            if (is("up") || is("down"))
            {
                const int direction = is("up") ? 1 : -1;
                if (keyboardTheme) { const int target = blockTarget(current, -direction, count); if (target >= 0) setListIndex(target); }
                else changeValue(direction, false);
                return true;
            }
            if (is("largeUp")) { changeValue(1, true); return true; }
            if (is("largeDown")) { changeValue(-1, true); return true; }
            if (is("left")) { changeStepWidth(-1); return true; }
            if (is("right")) { changeStepWidth(1); return true; }
            if (is("maximum")) { setValueBoundary(true); return true; }
            if (is("minimum")) { setValueBoundary(false); return true; }
            if (is("first")) { setListIndex(0); return true; }
            if (is("last")) { setListIndex(count - 1); return true; }
            if (keyboardTheme && chord.mods == lr608::shortcuts::shift && searchKey != 0) return true;
            if (keyboardTheme && chord.mods == 0)
            {
                const int offset = lr608::shortcuts::isFunctionKey(code) ? -1 : keyOffset(searchKey != 0 ? static_cast<int>(searchKey) : code);
                if (offset >= 0) { const int target = keyTarget(current, offset, count); if (target >= 0) { if(target==current){updateParameterLabel();announceMidiNavigation(selectedGridAutomationLine());}else setListIndex(target); } return true; }
                if (code == juce::KeyPress::upKey) { changeValue(1, false); return true; }
                if (code == juce::KeyPress::downKey) { changeValue(-1, false); return true; }
                if (code == juce::KeyPress::leftKey) { changeStepWidth(-1); return true; }
                if (code == juce::KeyPress::rightKey) { changeStepWidth(1); return true; }
                if (code == juce::KeyPress::pageUpKey) { changeValue(1, true); return true; }
                if (code == juce::KeyPress::pageDownKey) { changeValue(-1, true); return true; }
                if (code == juce::KeyPress::homeKey) { setValueBoundary(true); return true; }
                if (code == juce::KeyPress::endKey) { setValueBoundary(false); return true; }
            }
        }
    }
    if(slotBarSource)
    {
        // Like Alt+L, plain keys NAVIGATE.  The four physical Alt+D
        // columns contain respectively 3, 3, 3 and 1 vertical cells.
        if(!alt && !ctrl)
        {
            if(searchKey!=0)return selectNextSlotParameterStartingWith(searchKey,shift);
            if(code==juce::KeyPress::leftKey){moveInSlotGrid(0,-1);return true;}
            if(code==juce::KeyPress::rightKey){moveInSlotGrid(0,1);return true;}
            if(code==juce::KeyPress::upKey){moveInSlotGrid(-1,0);return true;}
            if(code==juce::KeyPress::downKey){moveInSlotGrid(1,0);return true;}
            if(code==juce::KeyPress::pageUpKey){moveInSlotGrid(-parameterPageStep,0);return true;}
            if(code==juce::KeyPress::pageDownKey){moveInSlotGrid(parameterPageStep,0);return true;}
            if(code==juce::KeyPress::homeKey){moveInSlotGrid(-3,0);return true;}
            if(code==juce::KeyPress::endKey){moveInSlotGrid(3,0);return true;}
            if(code==juce::KeyPress::returnKey){focusSlotValueAndAnnounce();return true;}
        }
        if(is("first")){focusSlotColumn(0);return true;}
        if(is("last")){focusSlotColumn(9);return true;}
        if(is("up") || is("right")){changeSlotBarValue(1,false,false,false);return true;}
        if(is("down") || is("left")){changeSlotBarValue(-1,false,false,false);return true;}
        if(is("largeUp")){changeSlotBarValue(1,true,false,false);return true;}
        if(is("largeDown")){changeSlotBarValue(-1,true,false,false);return true;}
        if(is("maximum")){changeSlotBarValue(0,false,true,true);return true;}
        if(is("minimum")){changeSlotBarValue(0,false,true,false);return true;}
    }
    if(source==&slotValue && !ctrl && !alt)
    {
        // The Alt+D Value is intentionally not a numeric TextEditor.
        if(code==juce::KeyPress::returnKey)
        {
            if(code==juce::KeyPress::returnKey && selectedSlotColumn==2 &&
               layerSelector.getText()=="Add Layer")addLayerFromSelector();
            focusSlotColumn(selectedSlotColumn);
            return true;
        }
        if(code==juce::KeyPress::upKey || code==juce::KeyPress::rightKey)
            {changeSlotBarValue(1,false,false,false);return true;}
        if(code==juce::KeyPress::downKey || code==juce::KeyPress::leftKey)
            {changeSlotBarValue(-1,false,false,false);return true;}
        if(code==juce::KeyPress::pageUpKey){changeSlotBarValue(1,true,false,false);return true;}
        if(code==juce::KeyPress::pageDownKey){changeSlotBarValue(-1,true,false,false);return true;}
        if(code==juce::KeyPress::homeKey){changeSlotBarValue(0,false,true,true);return true;}
        if(code==juce::KeyPress::endKey){changeSlotBarValue(0,false,true,false);return true;}
    }
    if (source == &pageSelector && ! alt
        && ! key.getModifiers().isCtrlDown() && ! key.getModifiers().isCommandDown()
        && juce::CharacterFunctions::isLetterOrDigit (character))
    {
        std::vector<int> matches;
        for (int page = 0; page < static_cast<int> (std::size (lr608::generated::pages)); ++page)
        {
            const auto name = juce::String (lr608::generated::pages[page].name).trimStart();
            if (name.isNotEmpty() && juce::CharacterFunctions::toLowerCase (name[0]) == character)
                matches.push_back (page + 1);
        }
        if (! matches.empty())
        {
            auto target = matches.front();
            if (const auto found = std::find (matches.begin(), matches.end(), pageSelector.getSelectedId());
                found != matches.end())
                target = std::next (found) == matches.end() ? matches.front() : *std::next (found);
            pageSelector.setSelectedId (target, juce::sendNotificationSync);
            return true;
        }
    }
    if (auto* editor = dynamic_cast<juce::TextEditor*> (source);
        editor != nullptr && parameterValue.isParentOf (editor))
    {
        if (code == juce::KeyPress::returnKey)
        {
            requestShortcutFocus (parameterSelector);
            return true;
        }
    }
    if (forcedID!=nullptr || shortcutSettings.original(chord) >= 0 || shortcutSettings.assigned(chord) >= 0) return true;
    if (code == juce::KeyPress::deleteKey && chord.mods == 0) { announce("Delete alone does not erase sounds. See Edit Shortcuts for deletion commands"); return true; }
    if (source == &parameterSelector && !alt && !ctrl)
    {
        if (const auto searchCharacter = keyboardTheme ? 0 : lr608ParameterSearchCharacter(key);
            searchCharacter != 0)
            return selectNextParameterStartingWith (searchCharacter, shift);
        if (code == juce::KeyPress::upKey) { moveInGrid (-1, 0); return true; }
        if (code == juce::KeyPress::downKey) { moveInGrid (1, 0); return true; }
        if (code == juce::KeyPress::leftKey) { moveInGrid (0, -1); return true; }
        if (code == juce::KeyPress::rightKey) { moveInGrid (0, 1); return true; }
        if (code == juce::KeyPress::pageUpKey || code == juce::KeyPress::pageDownKey)
        {
            const auto rows = currentGridRows();
            const auto current = parameterSelector.getSelectedItemIndex();
            const auto columnStart = (current / rows) * rows;
            const auto columnEnd = std::min (columnStart + rows - 1,
                                             static_cast<int> (visibleCatalogIndices.size()) - 1);
            const auto delta = code == juce::KeyPress::pageUpKey ? -parameterPageStep : parameterPageStep;
            setListIndex (std::clamp (current + delta, columnStart, columnEnd));
            return true;
        }
        if (code == juce::KeyPress::returnKey) { focusValueAndAnnounce(); return true; }
        if (code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey)
        {
            const auto rows = currentGridRows();
            const auto current = parameterSelector.getSelectedItemIndex();
            const auto first = (current / rows) * rows;
            setListIndex (code == juce::KeyPress::homeKey ? first : std::min (first + rows - 1,
                         static_cast<int> (visibleCatalogIndices.size()) - 1));
            return true;
        }
    }
    if (source == &parameterValue && !alt && !ctrl)
    {
        if (code == juce::KeyPress::returnKey) { parameterSelector.grabKeyboardFocus(); return true; }
        if (code == juce::KeyPress::upKey) { changeValue (1, false); return true; }
        if (code == juce::KeyPress::downKey) { changeValue (-1, false); return true; }
        if (code == juce::KeyPress::leftKey) { changeStepWidth (-1); return true; }
        if (code == juce::KeyPress::rightKey) { changeStepWidth (1); return true; }
        if (code == juce::KeyPress::pageUpKey) { changeValue (1, true); return true; }
        if (code == juce::KeyPress::pageDownKey) { changeValue (-1, true); return true; }
        if (code == juce::KeyPress::homeKey) { setValueBoundary (true); return true; }
        if (code == juce::KeyPress::endKey) { setValueBoundary (false); return true; }
    }
    // Keep unused arrow keys on buttons inside the plug-in. Without consuming
    // them, REAPER can treat Right/Down as host navigation and move focus out
    // of LR-608. Any modal or control-specific arrow handling above takes
    // precedence; this is only the safe fallback for ordinary buttons.
    if (! alt && ! ctrl
        && dynamic_cast<juce::Button*> (source) != nullptr
        && (code == juce::KeyPress::leftKey
            || code == juce::KeyPress::rightKey
            || code == juce::KeyPress::upKey
            || code == juce::KeyPress::downKey))
        return true;
    return false;
}
