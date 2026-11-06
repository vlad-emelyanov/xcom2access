// Shell recipes: the main menu, settings, the new-campaign flow, the in-game pause menu, the
// modal dialog, and save / load — docs/surfaces/shell.md. One TU per surface family, which is
// the axis these recipes were already grouped along inside menu_navigator.cpp; the split makes
// that grouping structural instead of a matter of where a banner happened to sit.

// Shared by every recipe TU: the recipe contract, the attach state a builder reads, the
// control-type registry and the companion-wire cache. See src/recipes/recipe_context.h.
#include "recipes/recipe_context.h"
#include "recipes/recipes.h"

#include "game_ui.h"
#include "keyboard_gate.h"
#include "log.h"
#include "narrator.h"
#include "vocab.h"

#include <cstdlib>
#include <windows.h>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace MenuNavigator {
namespace Recipes {
namespace {

// ---- the main menu recipe (UIFinalShell) ----

std::unique_ptr<GraphRender> BuildMainMenu()
{
    std::vector<GameUI::MenuItem> items = GameUI::ReadMainMenu(gScreen);
    if (items.empty())
        return nullptr; // treated as "closed" — focus state survives for the next good render

    GraphBuilder b;
    for (const GameUI::MenuItem& item : items) {
        // Stable content-id key (labels are unique on the shell); the button pointer rides
        // along as the tier-1 recovery token.
        ControlId id = ControlId::Referenced(item.handle, "shell/" + item.label);
        gFocus[id.StructuralKey] = FocusTarget{-1, item.handle, false};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(item.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (item.disabled) {
            // The state alone — a sighted player sees the graying without hovering. The
            // why-reason lives in the hover tooltip and speaks only on Space (OnTooltip).
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        // The game's "!" badge (new challenge live, unplayed Legacy content).
        if (item.attention) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Attention));
            vt.Announcements.back().Kind = kKindAttention;
        }
        // Semantic selected part (spec §3.2): the game's own focused button is where landings
        // and reconciliation resolve to.
        vt.Announcements.emplace_back(NodeAnnouncement(
            [focused = item.focused]() { return focused ? std::string(Vocab::Selected) : std::string(); },
            false, AnnouncementKinds::Selected));
        vt.OnActivate = [handle = item.handle]() { GameUI::ClickButton(handle); };
        vt.OnTooltip = PanelTooltipAction(item.handle);

        b.AddItem(std::move(id), std::move(vt));
    }

    // The rest of what a sighted player sees on this screen, in on-screen order after the menu
    // row: the My2K account button (bottom right), then the MOTD news ticker (bottom edge).
    // Neither joins gFocus: focus write-back would push the game's Navigator outside the menu
    // container (activation captures the handle directly, so Enter still works on My2K).
    GameUI::ShellExtras extras = GameUI::ReadShellExtras(gScreen);
    if (extras.my2kHandle) {
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::My2KAccount));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        const Vocab::Word* status = nullptr;
        switch (extras.my2kStatus) {
        case GameUI::My2KStatus::Offline: status = &Vocab::My2KOffline; break;
        case GameUI::My2KStatus::NotLinked: status = &Vocab::My2KNotLinked; break;
        case GameUI::My2KStatus::Linked: status = &Vocab::My2KLinked; break;
        case GameUI::My2KStatus::Unknown: break; // status query failed — label alone
        }
        if (status) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(std::string(*status)));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        vt.OnActivate = [handle = extras.my2kHandle]() { GameUI::ClickButton(handle); };
        vt.OnTooltip = PanelTooltipAction(extras.my2kHandle);
        b.AddItem(ControlId::Referenced(extras.my2kHandle, "shell/my2k"), std::move(vt));
    }
    if (extras.tickerHandle) {
        NodeVtable vt;
        vt.Type = &TickerType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(extras.tickerText));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        b.AddItem(ControlId::Referenced(extras.tickerHandle, "shell/ticker"), std::move(vt));
    }

    return b.Build();
}

void* ProbeMainMenu()
{
    void* shell = GameUI::FindMainMenuShell();
    return (shell && GameUI::IsScreenFocused(shell)) ? shell : nullptr;
}

std::string MainMenuName()
{
    return Vocab::ScreenMainMenu;
}

// ---- the settings recipe (UIOptionsPCScreen) ----

// The screen as a graph, three Tab-stops: the tab strip (Left/Right walk it, Enter selects),
// the current tab's rows (vertical), and the bottom buttons (horizontal — Save & Exit,
// Discard, Credits, GPU auto-detect). Tab cycles the stops; arrows never leave one.
std::unique_ptr<GraphRender> BuildOptions()
{
    GameUI::OptionsView view = GameUI::ReadOptions(gScreen);
    if (view.rows.empty() && view.buttons.empty())
        return nullptr;

    GraphBuilder b;

    b.BeginStop("tabs");
    b.StartRow();
    for (int i = 0; i < GameUI::kOptionsTabCount; i++) {
        std::string name
            = view.tabNames[i].empty() ? Vocab::TabFallback(i) : view.tabNames[i];
        ControlId id = ControlId::Structural("opts/tab/" + std::to_string(i));
        gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, true};

        NodeVtable vt;
        vt.Type = &TabType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(std::move(name)));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.Announcements.emplace_back(NodeAnnouncement(
            [sel = (i == view.currentTab)]() { return sel ? std::string(Vocab::Selected) : std::string(); },
            false, AnnouncementKinds::Selected));
        vt.OnActivate = [i]() { GameUI::SetOptionsTab(gScreen, i); };
        // Post-activation feedback: the fresh render's closure answers for the new state.
        vt.StateText = [sel = (i == view.currentTab)]() {
            return sel ? std::string(Vocab::Selected) : std::string();
        };
        b.AddItem(std::move(id), std::move(vt));
    }
    b.EndRow();

    b.BeginStop("content");
    std::string tabName = (view.currentTab >= 0 && view.currentTab < GameUI::kOptionsTabCount
                              && !view.tabNames[view.currentTab].empty())
        ? view.tabNames[view.currentTab]
        : Vocab::TabFallback(view.currentTab);
    b.PushContext(tabName);
    for (const GameUI::OptionRow& row : view.rows) {
        ControlId id = ControlId::Referenced(row.handle, "opts/row/" + row.label);
        gFocus[id.StructuralKey] = FocusTarget{row.index, nullptr, false};

        NodeVtable vt;
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;

        // The row's current value: a LIVE part, so game-driven changes (a preset applying, GPU
        // auto-detect finishing) re-speak just the value while the row stays focused. StateText
        // carries the same text for the synchronous adjust/toggle feedback path.
        std::string valueText;
        switch (row.widget) {
        case GameUI::OptionWidget::Checkbox:
            vt.Type = &CheckboxType();
            valueText = row.checked ? Vocab::Checked : Vocab::Unchecked;
            vt.OnActivate = [handle = row.handle]() {
                GameUI::SendRowCommand(handle, GameUI::kCmdEnter);
            };
            break;
        case GameUI::OptionWidget::Slider:
            vt.Type = &SliderType();
            valueText = Vocab::Percent(row.percent);
            // Disabled rows declare no adjust at all: the kernel's silent-refusal path, rather
            // than a command the game would refuse followed by a false state re-speak.
            if (!row.disabled)
                vt.OnAdjust = [handle = row.handle](int sign, bool) {
                    GameUI::SendRowCommand(handle,
                        sign > 0 ? GameUI::kCmdArrowRight : GameUI::kCmdArrowLeft);
                };
            break;
        case GameUI::OptionWidget::Spinner:
            vt.Type = &SpinnerType();
            valueText = row.value;
            if (!row.disabled)
                vt.OnAdjust = [handle = row.handle](int sign, bool) {
                    GameUI::SendRowCommand(handle,
                        sign > 0 ? GameUI::kCmdArrowRight : GameUI::kCmdArrowLeft);
                };
            break;
        case GameUI::OptionWidget::Dropdown:
            vt.Type = &DropdownType();
            valueText = row.value;
            if (!row.disabled)
                vt.OnAdjust = [handle = row.handle](int sign, bool) {
                    GameUI::AdjustDropdown(handle, sign);
                };
            break;
        case GameUI::OptionWidget::Button:
            vt.Type = &ButtonType();
            valueText = row.value; // the embedded button's own label ("Bindings")
            vt.OnActivate = [handle = row.handle]() {
                GameUI::SendRowCommand(handle, GameUI::kCmdEnter);
            };
            break;
        case GameUI::OptionWidget::ColorChip:
            // No settings row is a swatch; if one ever is, its hue is the value.
            vt.Type = &TextType();
            valueText = Vocab::ColourName(row.value);
            vt.OnActivate = [handle = row.handle]() {
                GameUI::SendRowCommand(handle, GameUI::kCmdEnter);
            };
            break;
        case GameUI::OptionWidget::Value:
        case GameUI::OptionWidget::Description:
            vt.Type = &TextType();
            valueText = row.value;
            // A description row may still carry the screen's click delegate; the row itself
            // ignores Enter when it has none.
            vt.OnActivate = [handle = row.handle]() {
                GameUI::SendRowCommand(handle, GameUI::kCmdEnter);
            };
            break;
        }
        if (!valueText.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(valueText));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
            vt.Announcements.back().Live = true;
            vt.StateText = [valueText]() { return valueText; };
        }
        if (row.disabled) {
            // The state alone; the why-reason is the row's hover tooltip (SetDisabled swaps
            // it in), so Space speaks it — same gating a sighted player gets.
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        // Space: the row's hover tooltip (description, or why-disabled reason). Rows carry it
        // on their BG child panel, hence the row-specific reader.
        vt.OnTooltip = [handle = row.handle]() {
            std::string tip = GameUI::ReadRowTooltip(handle);
            if (!tip.empty())
                Narrator::Say(Narrator::Channel::Aid, tip);
        };
        vt.Announcements.emplace_back(NodeAnnouncement(
            [sel = (row.index == view.selectedRow)]() {
                return sel ? std::string(Vocab::Selected) : std::string();
            },
            false, AnnouncementKinds::Selected));

        b.AddItem(std::move(id), std::move(vt));
    }
    b.PopContext();

    // Bottom buttons are their own stop: Tab reaches them, arrows stay inside the row list.
    b.BeginStop("buttons");
    b.StartRow();
    for (const GameUI::MenuItem& btn : view.buttons) {
        ControlId id = ControlId::Referenced(btn.handle, "opts/btn/" + btn.label);
        gFocus[id.StructuralKey] = FocusTarget{-1, btn.handle, true};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(btn.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (btn.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        vt.Announcements.emplace_back(NodeAnnouncement(
            [focused = btn.focused]() { return focused ? std::string(Vocab::Selected) : std::string(); },
            false, AnnouncementKinds::Selected));
        vt.OnActivate = [handle = btn.handle]() { GameUI::ClickButton(handle); };
        vt.OnTooltip = PanelTooltipAction(btn.handle);
        b.AddItem(std::move(id), std::move(vt));
    }
    b.EndRow();

    // First landing: the game's own selected row, else the first setting, else the first button
    // (never the tab strip — the player came here to change settings).
    ControlId start;
    for (const GameUI::OptionRow& row : view.rows) {
        if (start.IsValid() && row.index != view.selectedRow)
            continue;
        start = ControlId::Structural("opts/row/" + row.label);
        if (row.index == view.selectedRow)
            break;
    }
    if (!start.IsValid() && !view.buttons.empty())
        start = ControlId::Structural("opts/btn/" + view.buttons.front().label);
    if (start.IsValid())
        b.SetStart(std::move(start));

    return b.Build();
}

std::string OptionsName()
{
    std::string title = GameUI::ReadOptions(gScreen).title;
    return title.empty() ? Vocab::ScreenOptionsFallback : title;
}

// ---- the new-game recipes (UIShellDifficulty → UIChooseIronMan → UIShellNarrativeContent) ----

// A campaign-setup row as a node. These screens use only three of the mecha widget kinds —
// checkbox, description and value — and every row activates the same way, so one helper
// covers them all; the settings rows keep their own builder for sliders/spinners/dropdowns.
//
// `confirm`, when set, is the screen's own X: in controller mode UIShellDifficulty,
// UIShellNarrativeContent and the soundtrack picker all take X (and Start) as "go on", and their
// start button is drawn with the X glyph. The Menu layer hides X from the game and maps it to
// Backspace, so without this the game's own confirm key would go silent on these three screens.
void AddSetupRow(GraphBuilder& b, const GameUI::OptionRow& row, const std::string& key,
    FocusTarget focus, bool selected, std::function<void()> tooltip,
    std::function<void()> confirm = nullptr)
{
    ControlId id = ControlId::Referenced(row.handle, key);
    gFocus[id.StructuralKey] = focus;

    NodeVtable vt;
    vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;

    // A checkbox reads its state; anything else here is a line that does something when
    // pressed, which is a button however the game classifies its widget internally.
    std::string valueText;
    if (row.widget == GameUI::OptionWidget::Checkbox) {
        vt.Type = &CheckboxType();
        valueText = row.checked ? Vocab::Checked : Vocab::Unchecked;
    } else {
        vt.Type = &ButtonType();
        valueText = row.value;
    }
    if (!valueText.empty()) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(valueText));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        // LIVE: the game changes these under us — picking a difficulty unchecks the other
        // three, and Legend forces the tutorial off — and the watch reports that while the row
        // stays focused. StateText answers the synchronous post-activation feedback.
        vt.Announcements.back().Live = true;
        // ⛔ The synchronous feedback names the ROW: a bare "Checked" after A on a difficulty
        // row said nothing about which one, and the focused-row watch above stays value-only.
        vt.StateText = [label = row.label, valueText]() {
            std::string line = label;
            AppendPhrase(line, valueText);
            return line;
        };
    }
    if (row.disabled) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
        vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
    }
    vt.Announcements.emplace_back(NodeAnnouncement(
        [selected]() { return selected ? std::string(Vocab::Selected) : std::string(); }, false,
        AnnouncementKinds::Selected));

    vt.OnActivate = [handle = row.handle]() { GameUI::SendRowCommand(handle, GameUI::kCmdEnter); };
    vt.OnTooltip = std::move(tooltip);
    vt.OnSecondary = std::move(confirm);

    b.AddItem(std::move(id), std::move(vt));
}

// A large button (the launch buttons, the Ironman choices): activation runs the game's own
// click handler. Their panels are not always navigable, so focus write-back is opt-in.
void AddSetupButton(GraphBuilder& b, const GameUI::MenuItem& btn, const std::string& key,
    bool writeBackFocus, bool startsCampaign = false)
{
    ControlId id = ControlId::Referenced(btn.handle, key);
    if (writeBackFocus)
        gFocus[id.StructuralKey] = FocusTarget{-1, btn.handle, true};

    NodeVtable vt;
    vt.Type = &ButtonType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(btn.label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    if (btn.disabled) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
        vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
    }
    vt.Announcements.emplace_back(NodeAnnouncement(
        [focused = btn.focused]() { return focused ? std::string(Vocab::Selected) : std::string(); },
        false, AnnouncementKinds::Selected));
    vt.OnActivate = [handle = btn.handle, startsCampaign]() {
        if (startsCampaign)
            gCampaignStartMs = GetTickCount64();
        GameUI::ClickButton(handle);
    };
    vt.OnTooltip = PanelTooltipAction(btn.handle);

    b.AddItem(std::move(id), std::move(vt));
}

// Speak a fixed description on Space. Used where the text a sighted player reads in the
// screen's side panel is not a real tooltip and so cannot go through ReadRowTooltip.
std::function<void()> TextAction(std::string text)
{
    if (text.empty())
        return nullptr; // no handler → the kernel refuses silently
    return [text = std::move(text)]() { Narrator::Say(Narrator::Channel::Aid, text); };
}

// A row's own hover tooltip on Space (difficulty descriptions, why-disabled reasons).
std::function<void()> RowTooltipAction(void* handle)
{
    return [handle]() {
        std::string tip = GameUI::ReadRowTooltip(handle);
        if (!tip.empty())
            Narrator::Say(Narrator::Channel::Aid, tip);
    };
}

// The screen's X: press its start button through the game's own click handler. Null without one.
//
// ⛔ Controller mode only: the game handles X on these screens under ISCONTROLLERACTIVE alone, and
// Backspace is a live key in mouse mode, where claiming it would start a campaign from a keyboard
// the game never offered that to. The lambda re-checks, since the mode can flip after the render.
// `startsCampaign` stamps the navigator's quiet window (narrative screen only).
std::function<void()> StartConfirm(void* start, bool startsCampaign = false)
{
    if (!start || !KeyboardGate::ControllerMode())
        return nullptr;
    return [start, startsCampaign]() {
        if (!KeyboardGate::ControllerMode())
            return;
        if (startsCampaign)
            gCampaignStartMs = GetTickCount64();
        GameUI::ClickButton(start);
    };
}

// The difficulty screen. Two Tab-stops mirroring the game's two panels — the difficulty
// choices and the campaign options — plus the start button. While the Second Wave panel is
// open it REPLACES all three: the game clears the screen navigator and re-enables only that
// panel, so those are the only controls a sighted player can reach either.
std::unique_ptr<GraphRender> BuildDifficulty()
{
    GameUI::DifficultyView view = GameUI::ReadDifficulty(gScreen);
    const std::function<void()> confirm = StartConfirm(view.start.handle);

    GraphBuilder b;

    if (view.secondWaveOpen) {
        if (view.secondWave.empty())
            return nullptr;
        b.BeginStop("secondwave");
        b.PushContext(
            view.secondWaveTitle.empty() ? Vocab::GroupCampaignOptions : view.secondWaveTitle);
        for (const GameUI::OptionRow& row : view.secondWave) {
            // These rows' checkboxes are read-only: the screen's click delegate is the only
            // path that toggles them AND keeps the rival faction-HQ options exclusive.
            ControlId id = ControlId::Referenced(row.handle, "sw/" + row.label);
            gFocus[id.StructuralKey] = FocusTarget{row.index, nullptr, false};

            NodeVtable vt;
            vt.Type = &CheckboxType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            std::string valueText = row.checked ? Vocab::Checked : Vocab::Unchecked;
            vt.Announcements.emplace_back(NodeAnnouncement::Static(valueText));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
            vt.Announcements.back().Live = true;
            vt.StateText = [label = row.label, valueText]() {
                std::string line = label;
                AppendPhrase(line, valueText);
                return line;
            };
            if (row.disabled) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
                vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            }
            vt.Announcements.emplace_back(NodeAnnouncement(
                [sel = (row.index == view.secondWaveSelected)]() {
                    return sel ? std::string(Vocab::Selected) : std::string();
                },
                false, AnnouncementKinds::Selected));
            vt.OnActivate
                = [index = row.index]() { GameUI::ToggleSecondWaveOption(gScreen, index); };
            // The option's explanation lives in a localized array on the screen, not on the
            // row — it is the side-panel text a sighted player reads. Space speaks it.
            vt.OnTooltip = TextAction(GameUI::GetSecondWaveTooltip(gScreen, row.index));
            b.AddItem(std::move(id), std::move(vt));
        }
        b.PopContext();
        return b.Build();
    }

    if (view.difficulties.empty() && view.options.empty())
        return nullptr;

    // BuildMenu spawns the four rows and only then ticks the default difficulty, so for a
    // frame or two all four read unchecked. Attaching in that window lands on row 1 instead of
    // the selected difficulty and never corrects itself — the differ only re-speaks when the
    // focused IDENTITY changes, and it does not. Exactly one row checked is the readiness
    // test; until then this reads as "not built yet" and the navigator polls again.
    bool anyChecked = false;
    for (const GameUI::OptionRow& row : view.difficulties)
        anyChecked = anyChecked || row.checked;
    if (!view.difficulties.empty() && !anyChecked)
        return nullptr;

    b.BeginStop("difficulty");
    b.PushContext(Vocab::GroupDifficulty);
    for (const GameUI::OptionRow& row : view.difficulties) {
        // These four are a RADIO GROUP, so the semantic selection is the CHECKED one, not the
        // one the game's cursor happens to sit on (row 1 on arrival). That distinction is what
        // lands first focus on the difficulty actually chosen: the kernel resolves a landing to
        // the selected member of the stop, which is a stronger mechanism than SetStart and
        // overrides it. Everything else on this screen keeps focus as its selection.
        AddSetupRow(b, row, "diff/" + row.label, FocusTarget{-1, row.handle, false}, row.checked,
            RowTooltipAction(row.handle), confirm);
    }
    b.PopContext();

    b.BeginStop("options");
    b.PushContext(Vocab::GroupCampaignOptions);
    for (const GameUI::OptionRow& row : view.options) {
        AddSetupRow(b, row, "opt/" + row.label, FocusTarget{-1, row.handle, false}, row.focused,
            RowTooltipAction(row.handle), confirm);
    }
    b.PopContext();

    // The start button gets no focus write-back: the game calls DisableNavigation() on it, so
    // driving the navigator there would push focus somewhere the game refuses to keep it. It is
    // the LAST NODE of the options stop so Down reaches it: it used to sit alone in a stop that
    // only RB found, and nothing said so.
    if (view.start.handle)
        AddSetupButton(b, view.start, "diff/start", /*writeBackFocus*/ false);

    return b.Build();
}

std::string DifficultyName()
{
    std::string title = GameUI::ReadDifficulty(gScreen).title;
    if (title.empty())
        title = Vocab::ScreenDifficultyFallback;
    // A only checks a row here and the page never says what goes on: X is the game's CONTINUE.
    if (KeyboardGate::ControllerMode() && !GameUI::ReadDifficulty(gScreen).secondWaveOpen)
        AppendPhrase(title, std::string(Vocab::DifficultyConfirmHintPad));
    return title;
}

// The Ironman choice: a warning and two buttons, nothing else on the screen.
std::unique_ptr<GraphRender> BuildIronMan()
{
    GameUI::IronManView view = GameUI::ReadIronMan(gScreen);
    if (view.buttons.empty())
        return nullptr;

    GraphBuilder b;
    b.BeginStop("buttons");
    b.StartRow();
    for (const GameUI::MenuItem& btn : view.buttons)
        AddSetupButton(b, btn, "iron/" + btn.label, /*writeBackFocus*/ true);
    b.EndRow();
    return b.Build();
}

// The warning IS the screen — a sighted player reads it without hovering anything — so it is
// spoken on arrival rather than hidden behind the tooltip key.
std::string IronManName()
{
    GameUI::IronManView view = GameUI::ReadIronMan(gScreen);
    std::string name = view.title.empty() ? Vocab::ScreenIronManFallback() : view.title;
    AppendPhrase(name, view.body, ". ");
    return name;
}

// The optional-narrative screen: the expansion-narrative toggle and the DLC list in one stop
// (they read as one column on screen), then the button that actually starts the campaign.
std::unique_ptr<GraphRender> BuildNarrative()
{
    GameUI::NarrativeView view = GameUI::ReadNarrative(gScreen);
    if (!view.xpack.handle && view.rows.empty())
        return nullptr;

    const std::function<void()> confirm = StartConfirm(view.start.handle, /*startsCampaign*/ true);
    GraphBuilder b;
    b.BeginStop("content");
    if (view.xpack.handle) {
        // Not a list row: deselect the list so the game's own selection follows ours out of it.
        AddSetupRow(b, view.xpack, "narr/xpack", FocusTarget{-1, view.xpack.handle, true},
            view.xpack.focused, TextAction(view.xpackTooltip), confirm);
    }
    for (std::size_t i = 0; i < view.rows.size(); i++) {
        const GameUI::OptionRow& row = view.rows[i];
        // The row's summary shows in the side panel as focus moves; Space speaks it, the same
        // gating every other screen's descriptions get.
        AddSetupRow(b, row, "narr/" + row.label, FocusTarget{row.index, nullptr, false},
            row.index == view.selectedRow,
            TextAction(i < view.summaries.size() ? view.summaries[i] : std::string()), confirm);
    }

    // The last node of the one stop, so Down reaches it (it used to be a second stop only RB found).
    if (view.start.handle)
        AddSetupButton(b, view.start, "narr/start", /*writeBackFocus*/ false, /*startsCampaign*/ true);
    return b.Build();
}

std::string NarrativeName()
{
    std::string title = GameUI::ReadNarrative(gScreen).title;
    return title.empty() ? Vocab::ScreenNarrativeFallback() : title;
}

// View Controller Map (NS-119): the pause menu's modal showing an image of the pad. Its 16 labels
// are localized text the screen keeps, so the stop reads them as a column, "<button>: <action>",
// in the game's slot order. The button names are ours (the image carries them as icons); the
// actions are the game's own words, so an unused button reads "Unused" exactly as it is drawn.
std::unique_ptr<GraphRender> BuildControllerMap()
{
    const GameUI::ControllerMapView view = GameUI::ReadControllerMap(gScreen);
    static constexpr Vocab::Word kPadButtons[] = {Vocab::PadBtnA, Vocab::PadBtnX, Vocab::PadBtnB,
        Vocab::PadBtnY, Vocab::PadBtnLeftStick, Vocab::PadBtnRightStick, Vocab::PadBtnDpadSides,
        Vocab::PadBtnBack, Vocab::PadBtnStart, Vocab::PadBtnLB, Vocab::PadBtnRB, Vocab::PadBtnLT,
        Vocab::PadBtnRT, Vocab::PadBtnL3, Vocab::PadBtnR3, Vocab::PadBtnDpadVert};
    static_assert(sizeof(kPadButtons) / sizeof(kPadButtons[0]) == 16,
        "UIControllerMap.UIGamePad has sixteen slots");
    if (view.labels.size() != 16)
        return nullptr;

    GraphBuilder b;
    b.BeginStop("buttons");
    int shown = 0;
    for (std::size_t i = 0; i < view.labels.size(); i++) {
        if (view.labels[i].empty())
            continue;
        const std::string line =
            Vocab::Format(Vocab::ControllerMapRowFormat, kPadButtons[i], view.labels[i]);
        b.AddLabel(ControlId::Structural("cmap/" + std::to_string(i) + "/" + line),
            [line]() { return line; });
        shown++;
    }
    return shown ? b.Build() : nullptr;
}

std::string ControllerMapName()
{
    const GameUI::ControllerMapView view = GameUI::ReadControllerMap(gScreen);
    std::string name = view.title.empty()
        ? Vocab::GameString("UIControllerMap", "m_sControllerMap") : view.title;
    AppendPhrase(name, view.subtitle);
    return name;
}

// The soundtrack picker the difficulty screen's soundtrack row opens (Tactical Legacy Pack
// only). Same shape as the narrative screen: a choice list, then the confirm button.
std::unique_ptr<GraphRender> BuildSoundtrack()
{
    GameUI::SoundtrackView view = GameUI::ReadSoundtrack(gScreen);
    if (view.rows.empty())
        return nullptr;

    const std::function<void()> confirm = StartConfirm(view.start.handle);
    GraphBuilder b;
    b.BeginStop("content");
    for (const GameUI::OptionRow& row : view.rows) {
        AddSetupRow(b, row, "snd/" + row.label, FocusTarget{row.index, nullptr, false},
            row.index == view.selectedRow, RowTooltipAction(row.handle), confirm);
    }
    if (view.start.handle)
        AddSetupButton(b, view.start, "snd/start", /*writeBackFocus*/ false);
    return b.Build();
}

// Ours rather than the game's: this screen's localized title does not exist in the Community
// Highlander's rebuild of XComGame (see the UIShellSoundtrackPicker note in game_ui.cpp).
std::string SoundtrackName()
{
    return Vocab::ScreenSoundtrackFallback;
}

// ---- the in-game pause menu recipe (UIPauseMenu) ----

// Escape over a running campaign, in the tactical layer and on the Avenger alike. One vertical
// list of plain text rows, and WHICH rows depends on where the game is (save and restart come
// and go with the mission, difficulty and Second Wave only outside the shell) — so nothing here
// is positional; the list is read as it stands and activation goes back through its index.
std::unique_ptr<GraphRender> BuildPauseMenu()
{
    GameUI::PauseMenuView view = GameUI::ReadPauseMenu(gScreen);
    if (view.options.empty())
        return nullptr;

    GraphBuilder b;
    b.BeginStop("options");
    for (size_t i = 0; i < view.options.size(); i++) {
        const GameUI::MenuItem& opt = view.options[i];
        // The row's LIST index, not the options position — the two drift apart past a skipped
        // unlabeled row, and selection and activation both address the list.
        const int index = opt.index;

        ControlId id = ControlId::Referenced(opt.handle, "pause/" + opt.label);
        gFocus[id.StructuralKey] = FocusTarget{index, nullptr, false};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(opt.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (opt.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        vt.Announcements.emplace_back(NodeAnnouncement(
            [selected = opt.focused]() {
                return selected ? std::string(Vocab::Selected) : std::string();
            },
            false, AnnouncementKinds::Selected));
        // Read gScreen at activation rather than capturing it: the handler runs from the input
        // drain, a frame or more after this render, and the screen may have been rebuilt.
        vt.OnActivate = [index]() { GameUI::ActivatePauseMenuItem(gScreen, index); };
        vt.OnTooltip = ListItemTooltipAction(opt.handle);
        b.AddItem(std::move(id), std::move(vt));
    }
    return b.Build();
}

std::string PauseMenuName()
{
    std::string title = GameUI::ReadPauseMenu(gScreen).title;
    return title.empty() ? Vocab::ScreenPauseMenuFallback() : title;
}

// ---- the modal dialog recipe (UIDialogueBox) ----

// The confirmations the setup screens raise (turning the tutorial off, choosing Ironman,
// disabling the expansion narrative). The box is a PERMANENT screen that never takes stack
// focus, so it is probed on its queue instead — and probed FIRST, because the screen it covers
// still reports itself focused underneath.
std::unique_ptr<GraphRender> BuildDialog()
{
    // Nothing joins gFocus here — Flash-driven: no panels to drive the game's own focus onto.
    GameUI::DialogView view = GameUI::ReadDialog(gScreen);

    // Identity has to carry the dialog's text: one dialog can be replaced by another between
    // two polls (a callback raising the next), and without that the differ would see the same
    // node and stay silent about a question the player has not heard.
    const std::string key = view.title + "\n" + view.body + "\n";

    // Is this one of the pause menu's own leave-the-game questions (exit to the main menu, quit to
    // desktop, save and exit, restart)? Identified by the TITLE against the same localized strings
    // UIPauseMenu raises it with, so it holds in any language. Only an accept of these quiets the
    // pause menu the dialog uncovers; a save-overwrite confirm or any other dialog does not.
    bool leavesGame = false;
    for (const char* titleKey : {"m_kExitGameDialogue_title", "m_kQuitGameDialogue_title",
             "m_kSaveAndExitGameDialogue_title", "m_sRestartConfirm_title",
             "m_sRestartLadderConfirm_title"}) {
        const std::string known = GameUI::CleanText(GameUI::LocalizeString("UIPauseMenu", titleKey, "XComGame"));
        if (!known.empty() && known == view.title) {
            leavesGame = true;
            break;
        }
    }

    GraphBuilder b;
    b.BeginStop("buttons");
    // The question itself is a context, not the screen name: a REPLACED dialog gets no fresh
    // attach to speak a screen name with, and the landing readout carries only the node's own
    // path — so the text has to live in that path to be heard at all.
    // ⛔ AppendPhrase, not a bare ". ": these titles are the game's OWN sentences and plenty of
    // them end in a question mark — "Выйти в главное меню?" spoke as "…меню?. Все несохраненные"
    // in the 2026-09-04 ring, which is the doubled terminator the rule exists to prevent. It also
    // subsumes the empty-title case the ternary was hand-rolling: no left side, no separator.
    std::string question = view.title;
    AppendPhrase(question, view.body, ". ");
    if (!question.empty())
        b.PushContext(question, "", /*positions*/ false);
    b.StartRow();

    // The game gates its own Enter/Escape on these labels being non-empty; a dialog with
    // neither cannot be answered at all, so it becomes a read-only line carrying its text.
    if (view.accept.empty() && view.cancel.empty()) {
        std::string text = view.body.empty() ? view.title : view.body;
        if (text.empty())
            return nullptr;
        b.AddLabel(ControlId::Structural(key + "notice"), [text]() { return text; });
        b.EndRow();
        return b.Build();
    }

    struct Choice {
        const std::string& label;
        const char* suffix;
        bool (*Resolve)(void*);
    };
    const Choice choices[2] = {
        {view.accept, "accept", GameUI::DialogAccept},
        {view.cancel, "cancel", GameUI::DialogCancel},
    };
    std::vector<ControlId> buttons;
    for (const Choice& choice : choices) {
        if (choice.label.empty())
            continue;
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(choice.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        const bool isAccept = leavesGame && std::string(choice.suffix) == "accept";
        vt.OnActivate = [resolve = choice.Resolve, isAccept]() {
            if (isAccept)
                NoteDialogAccepted();
            resolve(gScreen);
        };
        ControlId id = ControlId::Structural(key + choice.suffix);
        buttons.push_back(id);
        b.AddItem(std::move(id), std::move(vt));
    }
    b.EndRow();

    // ACCEPT and CANCEL are one row, so Left and Right reach the second, and a D-pad press Down
    // went nowhere and said nothing: the game offers this box no focus at all (UIDialogueBox takes
    // A or Enter for the accept label and B or Escape for the cancel label, and spawns no
    // navigator), so the geometry is ours to guess and a pad player reaches for both axes. Up and
    // Down walk the same two buttons the row does.
    if (buttons.size() == 2) {
        b.Connect(buttons[0], GraphDir::Down, buttons[1]);
        b.Connect(buttons[1], GraphDir::Up, buttons[0]);
    }
    return b.Build();
}

void* ProbeDialog()
{
    // The finder only hands back a box that is actually showing something, so presence is the
    // whole readiness test here — there is no focus bit to consult.
    return GameUI::FindDialogScreen();
}

// Just the word: the dialog's own title and body ride in the graph as a context, so naming the
// screen only has to announce that a modal question has appeared.
std::string DialogName()
{
    return Vocab::ScreenDialog;
}

// ---- save / load recipe (UILoadGame, UISaveGame) ----
//
// The shell's first screen whose rows hold no words: UISaveLoadGameListItem.UpdateData pushes
// the date, the name and the mission into Flash and retains only the struct it built them from.
// So this is the squad-select split again — native reads which rows exist and which is selected,
// X2AccessSaveReader re-derives the text — and the recipe itself is deliberately the thinnest
// one in the file, because unlike the ant farm nothing here is un-ungated: the game's own
// OnUnrealCommand already walks the list with the arrows on mouse+keyboard, and its
// RawInputListener already deletes on Delete/Backspace. See docs/save-load-recon.md §2.
//
// ONE NODE PER ROW, and that is a decision rather than a shortcut. The row shows two buttons,
// but a second column would replace the one number a blind player cannot get any other way —
// "save 4 of 12" — with "1 of 2", because the builder stamps positions WITHIN a row that holds
// more than one item. The delete verb stays on the game's own key (which this layer must NOT
// claim: every other Delete claim in the project stands down while this screen is up) and is
// named once on attach, in the row's own localized word. Controller mode is the exception: the
// Menu layer hides the pad's X from the game, so the row carries a secondary that hands the
// screen FXS_BUTTON_X itself (see BuildSaveLoad).

constexpr const char* kSaveReaderClass = "X2AccessSaveReader";

// One row's words, as the companion re-derived them from the row's own save header.
// Read out NAME FIRST and the wall-clock timestamp LAST. The row draws them the other way round
// (UpdateData puts the timestamp at the head of its first line), and that is right for a glance
// but wrong for speech: a list of autosaves differs in the description, not in the minute it was
// written, so the timestamp is the part you sit through before reaching the part you wanted.
struct SaveWords {
    std::string desc;    // the player/auto save description — "АВТОСОХРАНЕНИЕ: Кампания 6, ..."
    std::string name;    // the game-type line
    std::string mission; // its detail
    std::string time;    // the formatted wall-clock timestamp
    bool isNew = false;  // the save screen's row 0
};

// Keyed by the row's OWN Index field, which is what the screen's SetSelection talks in — never
// by array position, so a null row in the middle of the list cannot shift the words along.
using SaveWordMap = std::unordered_map<int, SaveWords>;

// The companion call, cached on the ROW POINTERS like every other recipe's — the navigator
// re-renders about ten times a second and this walk is not free (the save screen's new-save row
// re-runs FillInHeaderForSave, which iterates the history). What this screen does differently is
// only what it does with the records AFTERWARDS: index them by the row's own `index=` rather than
// keep the emission order. So the fetch is a WireCache like the others and the index pass runs
// exactly when the cache actually refetched, which is what Generation() answers.
WireCache gSaveWords(kSaveReaderClass, "DescribeSaves");

// Controller mode's "DELETE: X" row hint is said ONCE per screen entry, on the first real save
// the player reaches - every row carrying it made each arrow press a sentence longer. Re-armed by
// the attach's name read (SaveLoadName) and by a different screen instance; the X action itself
// stays on every row.
bool gSaveDeleteHintSaid = false;
void* gSaveDeleteHintScreen = nullptr;

const SaveWordMap& FetchSaveWords(const std::vector<GameUI::SaveSlot>& slots)
{
    static SaveWordMap sWords;
    static unsigned sGeneration = 0;

    std::vector<void*> key;
    key.reserve(slots.size() + 1);
    key.push_back(gScreen);
    for (const GameUI::SaveSlot& slot : slots)
        key.push_back(slot.handle);

    const std::vector<WireRecord>& records = gSaveWords.Get(std::move(key));
    if (gSaveWords.Generation() == sGeneration)
        return sWords;
    sGeneration = gSaveWords.Generation();
    sWords.clear();

    for (const WireRecord& rec : records) {
        const std::string indexText = RecField(rec, "index");
        if (indexText.empty())
            continue;
        const int index = atoi(indexText.c_str());
        if (index < 0)
            continue;
        SaveWords words;
        words.desc = RecField(rec, "desc");
        words.name = RecField(rec, "name");
        words.mission = RecField(rec, "mission");
        words.time = RecField(rec, "time");
        // Presence is the flag — the producer sends `new` only on the save screen's row 0, and
        // whatever it carries as a value is not read.
        words.isNew = !RecFieldAll(rec, "new").empty();
        sWords[index] = std::move(words);
    }
    LOG_DEBUG("MenuNavigator: save/load — described %zu of %zu rows", sWords.size(), slots.size());
    return sWords;
}

// What the row reads out as. The button's own verb leads ONLY on the new-save row, where it is
// the thing that makes that row different from every other one ("НОВОЕ СОХРАНЕНИЕ"); on the
// rest it is the same word twelve times over and the save's own description is the content.
std::string SaveSlotLabel(const GameUI::SaveSlot& slot, const SaveWords* words)
{
    if (!words) {
        // No record for this row: the companion is missing, or the row carries no header at
        // all. The widget's own label is still a true statement about what is there.
        return slot.acceptLabel;
    }
    // ⛔ AppendPhrase, not a bare comma: `desc` is the engine's own save description, split out
    // of Header.Description, and the error-report branch ends it in a full stop.
    std::string line;
    if (words->isNew)
        AppendPhrase(line, slot.acceptLabel);
    AppendPhrase(line, words->desc);
    AppendPhrase(line, words->name);
    AppendPhrase(line, words->mission);
    AppendPhrase(line, words->time);
    return line.empty() ? slot.acceptLabel : line;
}

std::unique_ptr<GraphRender> BuildSaveLoad()
{
    if (gSaveDeleteHintScreen != gScreen) {
        gSaveDeleteHintScreen = gScreen;
        gSaveDeleteHintSaid = false;
    }
    GameUI::SaveLoadView view = GameUI::ReadSaveLoad(gScreen);

    GraphBuilder b;
    b.BeginStop("saves");

    // While a save or load is in flight the screen drops every key, and on a slow load the
    // silence is the thing players report. One node saying so is the honest readout — and the
    // differ speaks it, because the focused identity has changed.
    if (view.busy) {
        b.AddLabel(ControlId::Structural("saveload/busy"),
            []() { return std::string(Vocab::SaveLoadBusy); });
        return b.Build();
    }

    if (view.slots.empty()) {
        // A list that is genuinely empty (no saves yet) is what a sighted player sees too.
        b.AddLabel(ControlId::Structural("saveload/empty"),
            []() { return std::string(Vocab::SaveLoadEmpty); });
        return b.Build();
    }

    const SaveWordMap& words = FetchSaveWords(view.slots);

    for (const GameUI::SaveSlot& slot : view.slots) {
        if (!slot.handle)
            continue;
        auto found = words.find(slot.index);
        const std::string label
            = SaveSlotLabel(slot, found == words.end() ? nullptr : &found->second);
        if (label.empty())
            continue;

        ControlId id = ControlId::Referenced(slot.handle, "saveload/" + std::to_string(slot.index));
        const int index = slot.index;
        gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false,
            [index]() { GameUI::SetSaveLoadSelection(gScreen, index); }};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // Absent, unlabelled or genuinely disabled. A button the game merely HIDES on an unfocused
        // row (controller mode) is not any of those: ReadSaveLoad still hands it over, and the
        // activation below selects the row before it clicks.
        if (slot.acceptDisabled || !slot.accept) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        } else {
            // Re-read the screen at activation: the handler runs from the input drain, a frame
            // or more after this render, and a delete rebuilds every row. Matching on the row's
            // own Index is what makes that safe — an array position would have shifted.
            vt.OnActivate = [index]() {
                GameUI::SaveLoadView live = GameUI::ReadSaveLoad(gScreen);
                for (const GameUI::SaveSlot& s : live.slots) {
                    if (s.index == index) {
                        if (!live.saving)
                            NoteLoadStarted();
                        GameUI::ActivateSaveSlot(gScreen, s);
                        return;
                    }
                }
            };
        }
        // The pad's X is the delete verb in controller mode, and the Menu layer hides X from the
        // game and sends it as Backspace — which no claim takes here, so without this X did
        // nothing while the name line advertised it. The game's own controller path: select the
        // row, then hand the SCREEN its FXS_BUTTON_X (UILoadGame / UISaveGame.OnUnrealCommand ->
        // OnDelete, which acts on m_iCurrentSelection and raises the game's own confirm). Mouse
        // mode keeps no secondary, so its Backspace still reaches the game's RawInputListener.
        // Offered on every REAL save, not on a visible Delete: controller mode hides the button on
        // rows not yet focused, and the new-save row (id -1) is the only one OnDelete refuses.
        if (KeyboardGate::ControllerMode() && slot.id != -1) {
            // The verb's hint rides on the row it acts on, in the row's own localized word -
            // never on the screen name, where it was heard on entry, detached from any save and
            // before the list it applies to (live, pad). Said on the first real save reached
            // per entry only (gSaveDeleteHintSaid).
            if (!slot.deleteWord.empty()) {
                vt.Announcements.emplace_back(
                    [word = slot.deleteWord]() {
                        if (!KeyboardGate::ControllerMode() || gSaveDeleteHintSaid)
                            return std::string();
                        gSaveDeleteHintSaid = true;
                        return word + ": " + std::string(Vocab::KeyBackspacePad);
                    },
                    /*live*/ false, std::string());
            }
            vt.OnSecondary = [index]() {
                if (!KeyboardGate::ControllerMode())
                    return;
                GameUI::SaveLoadView live = GameUI::ReadSaveLoad(gScreen);
                for (const GameUI::SaveSlot& s : live.slots) {
                    if (s.index == index && s.id != -1) {
                        GameUI::SetSaveLoadSelection(gScreen, index);
                        GameUI::SendScreenCommand(gScreen, GameUI::kCmdButtonX);
                        return;
                    }
                }
            };
        }
        b.AddItem(std::move(id), std::move(vt));
    }
    return b.Build();
}

std::string SaveLoadName()
{
    gSaveDeleteHintSaid = false; // a fresh entry: the first real save row names the delete key
    GameUI::SaveLoadView view = GameUI::ReadSaveLoad(gScreen);
    std::string name = view.title;
    if (name.empty())
        name = view.saving ? Vocab::ScreenSaveFallback() : Vocab::ScreenLoadFallback();

    // The delete verb, named ONCE per screen entry, in the row's own localized word. A sighted
    // player reads it off the highlighted row's second button; this layer does not put that
    // button in the graph (see the section note), so this is where the affordance lives. The
    // game's own nav help offers nothing but Back on mouse+keyboard.
    // Controller mode says it on each real save row instead (BuildSaveLoad): Delete is hidden on
    // unfocused rows there, so the row the verb acts on is where the hint belongs.
    if (KeyboardGate::ControllerMode())
        return name;
    for (const GameUI::SaveSlot& slot : view.slots) {
        if (slot.remove != nullptr && !slot.deleteLabel.empty()) {
            AppendPhrase(name, slot.deleteLabel + ": " + std::string(Vocab::KeyBackspace), ". ");
            break;
        }
    }
    return name;
}

// ---- the character pool (UICharacterPool) and its pool files — docs/customize-recon.md §3 ----
//
// The main menu's roster of hand-made soldiers. THREE STOPS: the characters (checkbox rows —
// Enter toggles the box as the game's own row Enter does; Backspace opens the character, which
// vanilla puts on a gamepad button and nowhere on a keyboard), the actions (the edit verb again,
// as a button, then the six buttons the mouse build draws, each greyed with the game's reason),
// and the pool-usage dropdown. Escape stays the game's: OnCancel animates out and closes after
// its own delay.

std::unique_ptr<GraphRender> BuildCharacterPool()
{
    const GameUI::CharacterPoolView view = GameUI::ReadCharacterPool(gScreen);
    const std::string editLabel
        = view.editLabel.empty() ? std::string(Vocab::PoolEditFallback) : view.editLabel;

    GraphBuilder b;

    // ---- the characters ----
    b.BeginStop("characters");
    b.PushContext(view.title.empty() ? std::string(Vocab::ScreenCharacterPoolFallback) : view.title,
        "", /*positions*/ true);
    ControlId start;
    bool haveStart = false;
    for (const GameUI::OptionRow& row : view.rows) {
        const int index = row.index;
        ControlId id = ControlId::Referenced(row.handle, "pool/row/" + std::to_string(index));
        gFocus[id.StructuralKey] = FocusTarget{index, nullptr, false};

        NodeVtable vt;
        vt.Type = &CheckboxType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        const std::string state = row.checked ? Vocab::Checked : Vocab::Unchecked;
        vt.Announcements.emplace_back(NodeAnnouncement::Static(state));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        vt.Announcements.back().Live = true;
        vt.StateText = [state]() { return state; };
        // The edit verb, advertised on the row the way the game's own nav help advertises it:
        // an unadvertised verb is one nobody presses.
        vt.Announcements.emplace_back(NodeAnnouncement::Static(editLabel));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        vt.OnActivate = [index]() {
            GameUI::ToggleCharacterPoolRow(GameUI::ReadCharacterPool(gScreen), index);
        };
        vt.OnSecondary = [index]() {
            GameUI::EditCharacterPoolRow(GameUI::ReadCharacterPool(gScreen), index);
        };
        vt.OnTooltip = PanelTooltipAction(row.handle);

        if (!haveStart && (index == view.selected || !start.IsValid())) {
            start = id;
            haveStart = index == view.selected;
        }
        b.AddItem(std::move(id), std::move(vt));
    }
    if (view.rows.empty()) {
        // The game's own line for an empty pool is the reason it greys SELECT ALL with.
        const std::string empty
            = view.emptyLabel.empty() ? std::string(Vocab::PoolEmptyFallback) : view.emptyLabel;
        b.AddLabel(ControlId::Structural("pool/empty"), [empty]() { return empty; });
    }
    b.PopContext();

    // ---- the actions ----
    b.BeginStop("actions");
    b.StartRow();
    {
        // EDIT as a button too, for a player who Tabs to the actions before hearing the row
        // help. It acts on the row selected in the list, which the write-back keeps.
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(editLabel));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (view.rows.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        vt.OnActivate = []() {
            const GameUI::CharacterPoolView fresh = GameUI::ReadCharacterPool(gScreen);
            if (fresh.selected >= 0)
                GameUI::EditCharacterPoolRow(fresh, fresh.selected);
        };
        b.AddItem(ControlId::Structural("pool/edit"), std::move(vt));
    }
    for (const GameUI::MenuItem& btn : view.buttons) {
        ControlId id = ControlId::Referenced(btn.handle, "pool/btn/" + btn.label);
        // The list keeps its selection under the buttons: EDIT reads it.
        gFocus[id.StructuralKey] = FocusTarget{-1, btn.handle, false};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(btn.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (btn.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            // DisableButton(reason) parks the why as the button's tooltip — nothing selected,
            // nothing to select, everything already selected.
            const std::string reason = GameUI::ReadPanelTooltip(btn.handle);
            if (!reason.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }
        }
        vt.OnActivate = [handle = btn.handle]() { GameUI::ClickButton(handle); };
        vt.OnTooltip = PanelTooltipAction(btn.handle);
        b.AddItem(std::move(id), std::move(vt));
    }
    b.EndRow();

    // ---- pool usage ----
    if (view.usage.handle) {
        const GameUI::OptionRow& row = view.usage;
        b.BeginStop("usage");
        ControlId id = ControlId::Referenced(row.handle, "pool/usage");
        NodeVtable vt;
        vt.Type = &DropdownType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (!row.value.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(row.value));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
            vt.Announcements.back().Live = true;
            vt.StateText = [value = row.value]() { return value; };
        }
        if (row.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        } else {
            vt.OnAdjust = [handle = row.handle](int sign, bool) {
                GameUI::AdjustDropdown(handle, sign);
            };
        }
        // The row's BG carries the game's own explanation of the setting (m_strUsage_Tooltip).
        vt.OnTooltip = [handle = row.handle]() {
            std::string tip = GameUI::ReadRowTooltip(handle);
            if (!tip.empty())
                Narrator::Say(Narrator::Channel::Aid, tip);
        };
        b.AddItem(std::move(id), std::move(vt));
    }

    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::string CharacterPoolName()
{
    const GameUI::CharacterPoolView view = GameUI::ReadCharacterPool(gScreen);
    std::string name = view.title.empty() ? std::string(Vocab::ScreenCharacterPoolFallback) : view.title;
    AppendPhrase(name, view.subtitle);
    return name;
}

bool SetCharacterPoolListIndex(void* screen, int index)
{
    return GameUI::SetCharacterPoolSelection(GameUI::ReadCharacterPool(screen), index);
}

// The import / export picker: one list, whose meaning the header states (a pool to export
// into, a pool to import from, a character inside that pool). Enter picks — through the
// screen's own OnClickLocal, since its keyboard path picks only for a controller — and
// Backspace deletes a pool, offered exactly where the game draws a DELETE button.
std::unique_ptr<GraphRender> BuildPoolFiles()
{
    const GameUI::PoolFilesView view = GameUI::ReadPoolFiles(gScreen);

    GraphBuilder b;
    b.BeginStop("files");
    b.PushContext(view.title.empty() ? std::string(Vocab::ScreenPoolFilesFallback) : view.title,
        "", /*positions*/ true);
    ControlId start;
    bool haveStart = false;
    for (const GameUI::OptionRow& row : view.rows) {
        const int index = row.index;
        ControlId id = ControlId::Referenced(row.handle, "poolfiles/row/" + std::to_string(index));
        gFocus[id.StructuralKey] = FocusTarget{index, nullptr, false};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = [index]() {
            GameUI::ActivatePoolFilesRow(GameUI::ReadPoolFiles(gScreen), index);
        };
        if (row.widget == GameUI::OptionWidget::Button && !row.value.empty()) {
            // The row's DELETE button, as the secondary action — advertised by its own label.
            vt.Announcements.emplace_back(NodeAnnouncement::Static(row.value));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
            vt.OnSecondary = [index]() {
                GameUI::DeletePoolFilesRow(GameUI::ReadPoolFiles(gScreen), index);
            };
        }
        vt.OnTooltip = PanelTooltipAction(row.handle);

        if (!haveStart && (index == view.selected || !start.IsValid())) {
            start = id;
            haveStart = index == view.selected;
        }
        b.AddItem(std::move(id), std::move(vt));
    }
    if (view.rows.empty()) {
        b.AddLabel(ControlId::Structural("poolfiles/empty"),
            []() { return std::string(Vocab::PoolFilesEmpty); });
    }
    b.PopContext();
    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::string PoolFilesName()
{
    const GameUI::PoolFilesView view = GameUI::ReadPoolFiles(gScreen);
    std::string name = view.title.empty() ? std::string(Vocab::ScreenPoolFilesFallback) : view.title;
    // The subtitle is the mode — or, inside a file, that file's name.
    AppendPhrase(name, view.subtitle);
    return name;
}

bool SetPoolFilesListIndex(void* screen, int index)
{
    return GameUI::SetPoolFilesSelection(GameUI::ReadPoolFiles(screen), index);
}

// ---- the Tactical Legacy Pack hub (UITLEHub) — docs/surfaces/shell.md ----
//
// Three cards in a row, one per game mode, each a button: title, a NEW badge while the profile
// says the mode is unplayed, the mode's statistics, and LAUNCH. ONE STOP, the arrows walk the
// cards, Enter launches the game's own delegate for the card. The words come off the screen's
// localized fields (native); the numbers are the profile's, re-derived by X2AccessTLEReader the
// way OnInit derived them — the save-reader split, because the screen pushes them into Flash and
// retains none. The description sentence under each title goes on Space, the same gating every
// other setup screen's description gets.

constexpr const char* kTLEReaderClass = "X2AccessTLEReader";

// Keyed on the screen alone: the profile's hub statistics change only when a mode is PLAYED,
// which pops this screen, so one ask per attach is exact.
WireCache gTLEStats(kTLEReaderClass, "DescribeHub");

// The record for card `index` (its `index=` field), or null.
const WireRecord* FindTLECard(const std::vector<WireRecord>& records, int index)
{
    const std::string want = std::to_string(index);
    for (const WireRecord& rec : records) {
        if (RecField(rec, "index") == want)
            return &rec;
    }
    return nullptr;
}

// "<number> <label>", or nothing when either half is missing — a number with no label is a bare
// figure, and a label with no number is what the companion being absent looks like.
std::string TLEStat(const std::string& number, const std::string& label)
{
    if (number.empty() || label.empty())
        return std::string();
    return number + " " + label;
}

// The card's statistics as one Value part, in the order OnInit draws them. The meter stats end
// with the percentage the ring was filled to: the game draws that ring with no figure on it, and
// a count with no denominator says nothing about progress.
std::string TLECardStats(const GameUI::TLEHubView& view, int index, const WireRecord* rec)
{
    std::string line;
    if (!rec)
        return line;
    const std::string wins = RecField(*rec, "wins");
    const std::string high = RecField(*rec, "high");
    const std::string done = RecField(*rec, "done");
    const std::string pct = RecField(*rec, "pct");
    switch (index) {
    case 0: // Legacy Operations
        AppendPhrase(line, TLEStat(wins, view.ladderWins));
        AppendPhrase(line, TLEStat(high, view.highScore));
        AppendPhrase(line, TLEStat(RecField(*rec, "unlock"), view.unlock));
        AppendPhrase(line, TLEStat(done, RecField(*rec, "meter")));
        break;
    case 1: // Skirmish
        AppendPhrase(line, TLEStat(wins, view.victories));
        // The large stat draws its upper label, the number, then its lower label.
        {
            std::string created = view.missions;
            AppendPhrase(created, RecField(*rec, "created"), " ");
            AppendPhrase(created, view.created, " ");
            AppendPhrase(line, created);
        }
        break;
    case 2: // Challenge Archives
        AppendPhrase(line, TLEStat(wins, view.victories));
        AppendPhrase(line, TLEStat(high, view.highScore));
        AppendPhrase(line, TLEStat(done, view.completed));
        break;
    }
    if (!pct.empty())
        AppendPhrase(line, Vocab::Percent(atoi(pct.c_str())));
    return line;
}

std::unique_ptr<GraphRender> BuildTLEHub()
{
    const GameUI::TLEHubView view = GameUI::ReadTLEHub(gScreen);
    bool anyButton = false;
    for (const GameUI::TLEHubCard& card : view.cards)
        anyButton = anyButton || card.button != nullptr;
    if (!anyButton)
        return nullptr; // still spawning its buttons

    const std::vector<WireRecord>& records = gTLEStats.Get({gScreen});

    GraphBuilder b;
    b.BeginStop("modes");
    b.StartRow();
    for (int i = 0; i < 3; i++) {
        const GameUI::TLEHubCard& card = view.cards[i];
        if (!card.button)
            continue;
        const WireRecord* rec = FindTLECard(records, i);

        ControlId id = ControlId::Referenced(card.button, "tle/" + std::to_string(i));
        gFocus[id.StructuralKey] = FocusTarget{-1, card.button, false};

        NodeVtable vt;
        vt.Type = &ButtonType();
        // The title names the card; the LAUNCH word is what the button itself says, and it is
        // the same word on all three, so it rides as the value's tail rather than as the label.
        vt.Announcements.emplace_back(NodeAnnouncement::Static(
            card.title.empty() ? std::string(Vocab::ScreenTLEHubFallback()) : card.title));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // The game's own NEW tag (m_New), shown while the profile records no play of the mode —
        // the same condition OnInit tests, evaluated by the companion over the same numbers.
        if (rec && !RecFieldAll(*rec, "new").empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(
                view.newBadge.empty() ? std::string(Vocab::Attention) : view.newBadge));
            vt.Announcements.back().Kind = kKindAttention;
        }
        std::string value = TLECardStats(view, i, rec);
        AppendPhrase(value, view.launch);
        if (!value.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(value));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        vt.Announcements.emplace_back(NodeAnnouncement(
            [focused = card.focused]() {
                return focused ? std::string(Vocab::Selected) : std::string();
            },
            false, AnnouncementKinds::Selected));
        vt.OnActivate = [handle = card.button]() { GameUI::ClickButton(handle); };
        vt.OnTooltip = TextAction(card.details);
        b.AddItem(std::move(id), std::move(vt));
    }
    b.EndRow();
    return b.Build();
}

std::string TLEHubName()
{
    const GameUI::TLEHubView view = GameUI::ReadTLEHub(gScreen);
    std::string name = view.title.empty() ? std::string(Vocab::ScreenTLEHubFallback()) : view.title;
    AppendPhrase(name, view.subtitle);
    return name;
}

} // namespace

// ---- the recipes this file defines ----
//
// ⛔ THE PROBE ORDER IS NOT HERE. It is the `kRecipes` array literal in menu_navigator.cpp,
// the one place that lists every recipe in a single readable sequence next to the loop that
// consumes it. Adding a recipe means adding it there as well as declaring it in recipes.h; a
// recipe declared and never listed is a screen that is silently never probed. Each definition
// below keeps the sentence that argues where in that order it belongs.

const Recipe kDialogRecipe{"dialog", ProbeDialog, BuildDialog, DialogName};
const Recipe kNarrativeRecipe{
    "narrative content", ProbeFocused<GameUI::FindNarrativeScreen>, BuildNarrative, NarrativeName,
    GameUI::SetNarrativeIndex};
const Recipe kControllerMapRecipe{"controller map",
    ProbeFocused<GameUI::FindControllerMapScreen>, BuildControllerMap, ControllerMapName};
const Recipe kIronManRecipe{
    "ironman", ProbeFocused<GameUI::FindIronManScreen>, BuildIronMan, IronManName};
const Recipe kSoundtrackRecipe{
    "soundtrack", ProbeFocused<GameUI::FindSoundtrackScreen>, BuildSoundtrack, SoundtrackName,
    GameUI::SetSoundtrackIndex};
// ⛔ Focused AND topmost, not ProbeFocused alone: UIOptionsPCScreen.OnLoseFocus skips super, so
// its focused bit never clears and a screen pushed over Settings (Mod Config Menu, key bindings,
// credits) left this recipe attached under it — the navigator re-probes only the attached recipe,
// so the screen on top never got its turn (docs/surfaces/shell.md, Settings).
void* ProbeOptions()
{
    void* screen = GameUI::FindOptionsScreen();
    return (screen && GameUI::IsScreenFocused(screen) && GameUI::IsTopmostScreen(screen))
        ? screen
        : nullptr;
}
const Recipe kOptionsRecipe{
    "settings", ProbeOptions, BuildOptions, OptionsName, GameUI::SetOptionsListIndex};
// The Second Wave list is the only UIList on the difficulty screen; the rest of its controls
// hang off plain panels and take the SetSelectedNavigation path instead.
const Recipe kDifficultyRecipe{
    "difficulty", ProbeFocused<GameUI::FindDifficultyScreen>, BuildDifficulty, DifficultyName,
    GameUI::SetSecondWaveIndex};
// Below the setup screens it can open (difficulty, Second Wave, settings) and above nothing —
// it is the bottom of the in-game stack the way the shell is the bottom of the menu stack.
// ⛔ Focused AND on the stack, not ProbeFocused alone. FindScreen falls back to an object scan when
// the class is not on the stack (it has to, for a world change), and after a load that scan
// returns the OLD pause menu: its focused bit is still set, no OnRemoved ever ran, and the new
// stack never held it. The recipe attached to the corpse and read "Pause menu, Return to game"
// over a freshly loaded campaign. The pause menu is always pushed, so a copy that is not the
// topmost live stack entry is not the one the player is looking at.
void* ProbePauseMenu()
{
    void* screen = GameUI::FindPauseMenu();
    return (screen && GameUI::IsScreenFocused(screen) && GameUI::IsTopmostScreen(screen))
        ? screen
        : nullptr;
}
const Recipe kPauseMenuRecipe{
    "pause menu", ProbePauseMenu, BuildPauseMenu, PauseMenuName,
    GameUI::SetPauseMenuIndex};
const Recipe kMainMenuRecipe{"main menu", ProbeMainMenu, BuildMainMenu, MainMenuName};

// Above the pause menu and the shell it is opened from, below any dialog it raises.
const Recipe kSaveLoadRecipe{
    "save/load", ProbeFocused<GameUI::FindSaveLoadScreen>, BuildSaveLoad, SaveLoadName};

// The character pool over the shell; its picker over the pool; the customization family over
// either (its own recipe, in the strategy file). All three raise only dialogs and the text-entry
// dialog above themselves.
const Recipe kCharacterPoolRecipe{"character pool", ProbeFocused<GameUI::FindCharacterPoolScreen>,
    BuildCharacterPool, CharacterPoolName, SetCharacterPoolListIndex};
const Recipe kPoolFilesRecipe{"pool files", ProbeFocused<GameUI::FindPoolFilesScreen>,
    BuildPoolFiles, PoolFilesName, SetPoolFilesListIndex};

// The Tactical Legacy Pack hub over the shell; the three mode menus it opens are pushed over it
// and have no recipes yet, so nothing but dialogs contends with it from above.
const Recipe kTLEHubRecipe{
    "legacy hub", ProbeFocused<GameUI::FindTLEHubScreen>, BuildTLEHub, TLEHubName};

} // namespace Recipes
} // namespace MenuNavigator
