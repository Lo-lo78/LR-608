// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ShortcutEditorPanel.h"
#include "IncrementalParameterSearch.h"
#include <vector>

namespace lr608::ui
{
// In-editor keyboard menu. It deliberately shares the original PopupMenu's
// command IDs, labels, enabled and checked state; no second command dispatcher.
class AccessibleCommandMenu final : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
    struct Entry
    {
        juce::String text;
        int id = 0;
        bool enabled = true, checked = false;
        std::vector<Entry> children;
    };
    struct Page { juce::String title; std::vector<Entry> entries; int selected = 0; };
    std::vector<Page> pages;
    shortcuts::CommandList list;
    juce::Label heading, status;
    IncrementalParameterSearch search;
    std::function<void(int)> completed;
    bool refreshing = false;

    static std::vector<Entry> read(const juce::PopupMenu& menu)
    {
        std::vector<Entry> result;
        juce::PopupMenu::MenuItemIterator iterator(menu, false);
        while (iterator.next())
        {
            const auto& item = iterator.getItem();
            if (item.isSeparator || item.isSectionHeader) continue;
            Entry e { item.text, item.itemID, item.isEnabled, item.isTicked, {} };
            if (item.subMenu != nullptr) e.children = read(*item.subMenu);
            if (e.id != 0 || !e.children.empty()) result.push_back(std::move(e));
        }
        return result;
    }
    int getNumRows() override { return pages.empty() ? 0 : int(pages.back().entries.size()); }
    juce::String getNameForRow(int row) override
    {
        if (!juce::isPositiveAndBelow(row,getNumRows())) return {};
        const auto& e = pages.back().entries[size_t(row)];
        return e.text + (e.children.empty() ? "" : ", submenu") + (e.checked ? ", checked" : "")
            + (e.enabled ? "" : ", unavailable");
    }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        g.fillAll(selected ? juce::Colour::fromRGB(0xe0,0x8e,0x38) : juce::Colour::fromRGB(0x2a,0x30,0x35));
        g.setColour(selected ? juce::Colours::black : juce::Colours::white);
        g.setFont(juce::FontOptions(16.0f));
        g.drawFittedText(getNameForRow(row),10,0,w-20,h,juce::Justification::centredLeft,1);
    }
    void report(bool includeTitle)
    {
        if (pages.empty()) return;
        auto text = getNameForRow(list.getSelectedRow());
        if (text.isEmpty()) text = "Empty menu";
        list.setTitle(text);
        if (includeTitle) text = pages.back().title + ". " + text;
        status.setText(text,juce::dontSendNotification);
        announceToActiveScreenReader(status,text);
    }
    void selectedRowsChanged(int) override { if (!refreshing && isShowing()) report(false); }
    void returnKeyPressed(int row) override { activate(row,false); }
    void listBoxItemDoubleClicked(int row,const juce::MouseEvent&) override { activate(row,false); }
    void focusList()
    {
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        list.grabKeyboardFocus();
        if (auto* h = list.getAccessibilityHandler()) h->grabFocus();
    }
    void refreshPage()
    {
        if (pages.empty()) return;
        search.reset();
        {
            const juce::ScopedValueSetter<bool> guard(refreshing,true);
            heading.setText(pages.back().title,juce::dontSendNotification);
            list.updateContent();
            list.deselectAllRows();
            if (getNumRows()>0)
            {
                list.selectRow(juce::jlimit(0,getNumRows()-1,pages.back().selected));
                list.scrollToEnsureRowIsOnscreen(list.getSelectedRow());
            }
        }
        list.setTitle(getNumRows()>0?getNameForRow(list.getSelectedRow()):juce::String("Empty menu"));
        focusList(); report(true);
    }
    void select(int row)
    {
        if (!juce::isPositiveAndBelow(row,getNumRows()) || row==list.getSelectedRow()) return;
        list.selectRow(row); list.scrollToEnsureRowIsOnscreen(row);
    }
    void finish(int id)
    {
        auto callback=std::move(completed);
        setVisible(false); pages.clear();
        if (callback) callback(id);
    }
    void activate(int row,bool submenuOnly)
    {
        if (!juce::isPositiveAndBelow(row,getNumRows())) return;
        auto e=pages.back().entries[size_t(row)];
        if (!e.enabled) return;
        if (!e.children.empty())
        {
            pages.back().selected=row;
            pages.push_back({e.text,std::move(e.children),0}); refreshPage(); return;
        }
        if (!submenuOnly && e.id!=0) finish(e.id);
    }
    bool handle(const juce::KeyPress& key)
    {
        if (!isShowing()) return false;
        const auto code=key.getKeyCode();
        using K=juce::KeyPress;
        if (code==K::escapeKey) { finish(0); return true; }
        const auto mods=key.getModifiers();
        if (mods.isAltDown() || mods.isCtrlDown() || mods.isCommandDown()) return true;
        const int row=list.getSelectedRow();
        if (code==K::upKey || code==K::downKey || code==K::homeKey || code==K::endKey || code==K::pageUpKey || code==K::pageDownKey)
        {
            search.reset();
            const auto target=code==K::homeKey?0:code==K::endKey?getNumRows()-1:row+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-8:8);
            if (getNumRows()>0) select(juce::jlimit(0,getNumRows()-1,target));
            return true;
        }
        if (code==K::leftKey || code==K::backspaceKey)
        {
            if (pages.size()>1) { pages.pop_back(); refreshPage(); }
            return true;
        }
        if (code==K::rightKey || code==K::returnKey || key.getTextCharacter()==' ')
        { activate(row,code==K::rightKey); return true; }
        const auto c=key.getTextCharacter();
        if (juce::CharacterFunctions::isLetterOrDigit(c) && getNumRows()>0)
        {
            const auto match=search.next(static_cast<wchar_t>(c),juce::jmax(0,row),getNumRows(),mods.isShiftDown()?-1:1,
                juce::Time::getMillisecondCounter(),[this](int i){return std::wstring(pages.back().entries[size_t(i)].text.toWideCharPointer());});
            if (match>=0) select(match);
        }
        return true; // Tab and unrelated shortcuts never escape the overlay.
    }
    bool keyPressed(const juce::KeyPress& key,juce::Component*) override { return handle(key); }
public:
    AccessibleCommandMenu()
    {
        setTitle("Command menu");
        setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        heading.setAccessible(false); heading.setFont(juce::FontOptions(20.0f));
        heading.setColour(juce::Label::textColourId,juce::Colours::white);
        status.setTitle("Menu status"); status.setColour(juce::Label::textColourId,juce::Colours::white);
        list.setModel(this); list.setAccessible(true); list.setWantsKeyboardFocus(true);
        list.setDescription("Arrow keys navigate. Right opens submenu. Left or Backspace returns. Enter selects. Escape closes.");
        list.setRowHeight(32); list.setMultipleSelectionEnabled(false);
        list.onKey=[this](const juce::KeyPress& k){return handle(k);};
        list.addKeyListener(this);
        addAndMakeVisible(heading); addAndMakeVisible(list); addAndMakeVisible(status);
    }
    ~AccessibleCommandMenu() override { list.removeKeyListener(this); list.setModel(nullptr); }
    void open(const juce::String& title,const juce::PopupMenu& menu,std::function<void(int)> callback,int initialRow=0)
    {
        completed=std::move(callback); pages.clear(); pages.push_back({title,read(menu),initialRow});
        setVisible(true); toFront(false); refreshPage();
        juce::MessageManager::callAsync([safe=juce::Component::SafePointer<AccessibleCommandMenu>(this)]
        { if (safe!=nullptr && safe->isShowing() && !safe->list.hasKeyboardFocus(true)) { safe->focusList(); safe->report(true); } });
    }
    bool handleKey(const juce::KeyPress& key) { return handle(key); }
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour::fromRGB(0x20,0x25,0x2a)); }
    void resized() override { auto area=getLocalBounds().reduced(16); heading.setBounds(area.removeFromTop(36)); status.setBounds(area.removeFromBottom(30)); list.setBounds(area); }
};
}
