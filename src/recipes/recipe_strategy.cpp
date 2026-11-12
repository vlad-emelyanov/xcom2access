// Strategy-layer recipes: squad select, the armory loadout, the geoscape's mission tray and the
// popup family — docs/surfaces/strategy.md.

// Shared by every recipe TU: the recipe contract, the attach state a builder reads, the
// control-type registry and the companion-wire cache. See src/recipes/recipe_context.h.
#include "recipes/recipe_context.h"
#include "recipes/recipes.h"

#include "doom_meter.h" // CountdownLine — the Avatar stop and the change watch share the words
#include "game_ui.h"
#include "geo_scanner.h"
#include "keyboard_gate.h"
#include "log.h"
#include "narrator.h"
#include "vocab.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace MenuNavigator {
namespace Recipes {
namespace {

// Campaign win/loss and the fallen-soldier card retain their data in script,
// while Flash owns the drawn text. The companion reuses the screens' own values.
constexpr const char* kEndGameReaderClass = "X2AccessEndGameReader";
WireCache gEndGameWords(kEndGameReaderClass, "DescribeEndGame");
WireCache gMemorialWords(kEndGameReaderClass, "DescribeMemorial");

const std::vector<WireRecord>& EndGameWords()
{
    // The current page and world-stat availability change without replacing the screen.
    return gEndGameWords.Get({gScreen}, 0, true);
}

const std::vector<WireRecord>& MemorialWords()
{
    // Editing an epitaph returns from a dialog to the same screen and widgets.
    return gMemorialWords.Get({gScreen}, 0, true);
}

std::unique_ptr<GraphRender> BuildEndGame()
{
    const auto& words = EndGameWords();
    const WireRecord* header = FindRecord(words, "header");
    if (!header)
        return nullptr;
    const std::string page = RecField(*header, "number");
    const std::string prefix = "endgame/" + page + "/";
    GraphBuilder b;
    b.BeginStop("summary");
    const std::string pageLine = JoinPhrases(RecField(*header, "page"), page);
    b.AddLabel(ControlId::Structural(prefix + "page"), [pageLine]() { return pageLine; });
    if (page == "1/5") {
        const std::string difficulty
            = JoinPhrases(RecField(*header, "difficulty"), RecField(*header, "level"));
        if (!difficulty.empty())
            b.AddLabel(ControlId::Structural(prefix + "difficulty"),
                [difficulty]() { return difficulty; });
        const std::string ironman = RecField(*header, "ironman");
        if (!ironman.empty())
            b.AddLabel(ControlId::Structural(prefix + "ironman"),
                [ironman]() { return ironman; });
        const std::string date = JoinPhrases(RecField(*header, "date"), RecField(*header, "day"));
        if (!date.empty())
            b.AddLabel(ControlId::Structural(prefix + "date"), [date]() { return date; });
        if (const WireRecord* doom = FindRecord(words, "doom")) {
            const std::string line
                = JoinPhrases(RecField(*doom, "label"), RecField(*doom, "value"));
            if (!line.empty())
                b.AddLabel(ControlId::Structural(prefix + "doom"), [line]() { return line; });
        }
    }

    b.BeginStop("stats");
    const WireRecord* firstStat = FindRecord(words, "stat");
    std::vector<std::string> headings;
    if (firstStat) {
        headings.push_back(RecField(*firstStat, "youlabel"));
        if (!RecField(*firstStat, "worldlabel").empty())
            headings.push_back(RecField(*firstStat, "worldlabel"));
    }
    GraphSheet sheet(b, prefix + "stats/",
        SheetConfig{Vocab::TableBlank, Vocab::RoleTable, &TextType()});
    sheet.Region(RecField(*header, "summary"), headings);
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "stat")
            continue;
        const std::string label = RecField(rec, "label");
        const std::string you = RecField(rec, "you");
        const std::string world = RecField(rec, "world");
        const std::string yourResult = JoinPhrases(RecField(rec, "youlabel"), you);
        const std::string worldResult = JoinPhrases(RecField(rec, "worldlabel"), world);
        NodeVtable primary;
        primary.Type = &TextType();
        primary.Announcements.emplace_back(NodeAnnouncement::Static(label));
        primary.Announcements.back().Kind = AnnouncementKinds::Label;
        primary.Announcements.emplace_back(NodeAnnouncement::Static(yourResult));
        primary.Announcements.back().Kind = AnnouncementKinds::Value;
        if (!world.empty()) {
            primary.Announcements.emplace_back(NodeAnnouncement::Static(worldResult));
            primary.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        std::vector<std::function<std::string()>> cells;
        cells.push_back([you]() { return you; });
        if (!headings.empty() && headings.size() > 1)
            cells.push_back([world]() { return world; });
        // Fixed rows within one page; the page-specific sheet key supplies identity.
        sheet.Row(std::move(primary), nullptr, std::move(cells));
    }
    sheet.Finish();

    b.BeginStop("pages");
    b.StartRow(prefix + "buttons");
    if (page != "1/5") {
        NodeVtable back;
        back.Type = &ButtonType();
        back.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::ReportBack()));
        back.Announcements.back().Kind = AnnouncementKinds::Label;
        back.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEscape); };
        b.AddItem(ControlId::Structural(prefix + "back"), std::move(back));
    }
    NodeVtable next;
    next.Type = &ButtonType();
    next.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::PopupContinue()));
    next.Announcements.back().Kind = AnnouncementKinds::Label;
    next.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEnter); };
    b.AddItem(ControlId::Structural(prefix + "continue"), std::move(next));
    b.EndRow();
    return b.Build();
}

std::string EndGameName()
{
    const WireRecord* header = FindRecord(EndGameWords(), "header");
    return header ? RecField(*header, "title") : std::string();
}

std::unique_ptr<GraphRender> BuildMemorialDetails()
{
    const auto& words = MemorialWords();
    const WireRecord* header = FindRecord(words, "header");
    if (!header)
        return nullptr;
    GraphBuilder b;
    b.BeginStop("soldier");
    // The game hands the card FullNick, which already starts with the SHORT rank ("Rk. Fiona
    // Duff"); the speech normaliser (src/speech_normalise.h) expands that and collapses it against
    // the rank said before it. A rookie's class name IS the rank name, so the class is dropped
    // when it only repeats the rank ("Rookie, Fiona Duff, Rookie" otherwise).
    const std::string rank = RecField(*header, "rank");
    std::string identity = JoinPhrases(rank, RecField(*header, "name"));
    if (RecField(*header, "class") != rank)
        identity = JoinPhrases(identity, RecField(*header, "class"));
    b.AddLabel(ControlId::Structural("memorial/identity"),
        [identity]() { return identity; });
    for (const char* key : {"date", "missions", "kills"}) {
        const std::string labelKey = std::string(key) + "Label";
        const std::string line = JoinPhrases(RecField(*header, labelKey.c_str()), RecField(*header, key));
        if (!line.empty())
            b.AddLabel(ControlId::Structural(std::string("memorial/") + key),
                [line]() { return line; });
    }
    b.BeginStop("service");
    if (const WireRecord* section = FindRecord(words, "section"))
        b.SetRegion(RecField(*section, "label"));
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "stat")
            continue;
        const std::string index = RecField(rec, "index");
        const std::string line = JoinPhrases(RecField(rec, "label"), RecField(rec, "value"));
        if (!line.empty())
            b.AddLabel(ControlId::Structural("memorial/stat/" + index),
                [line]() { return line; });
    }
    if (const WireRecord* epitaph = FindRecord(words, "epitaph")) {
        b.BeginStop("epitaph");
        const std::string line
            = JoinPhrases(RecField(*epitaph, "label"), RecField(*epitaph, "value"));
        b.AddLabel(ControlId::Structural("memorial/epitaph"), [line]() { return line; });
    }
    b.BeginStop("actions");
    b.StartRow("memorial/buttons");
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "button")
            continue;
        const int action = RecField(rec, "action") == "pool" ? 1 : 0;
        const std::string label = RecField(rec, "label");
        if (label.empty())
            continue;
        NodeVtable button;
        button.Type = &ButtonType();
        button.Announcements.emplace_back(NodeAnnouncement::Static(label));
        button.Announcements.back().Kind = AnnouncementKinds::Label;
        button.OnActivate = [action]() {
            CallCompanionVerb(gMemorialWords, kEndGameReaderClass, "ActivateMemorial", action);
        };
        b.AddItem(ControlId::Structural("memorial/button/" + std::to_string(action)),
            std::move(button));
    }
    NodeVtable back;
    back.Type = &ButtonType();
    back.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::ReportBack()));
    back.Announcements.back().Kind = AnnouncementKinds::Label;
    back.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEscape); };
    b.AddItem(ControlId::Structural("memorial/back"), std::move(back));
    b.EndRow();
    return b.Build();
}

std::string MemorialDetailsName()
{
    const WireRecord* section = FindRecord(MemorialWords(), "section");
    return section ? RecField(*section, "label") : std::string();
}

// ---- squad select recipe (UISquadSelect) ----
//
// The last gate before every mission. Unlike the shell screens this one already HAS working
// keyboard navigation (UIList_SquadEditor handles the arrows, Tab and Enter with no controller
// gate — measured live), so a recipe has to earn its place. It does, twice over: the controls a
// sighted player uses most — launch, and the strip/build/boost verbs — are not on vanilla's
// focus path AT ALL (UINavigationHelp dispatches them from OnMouseEvent alone, and LaunchButton
// is bIsNavigable false), and the mission header no focus ever visits. As graph nodes they cost
// nothing; as a narrate-only reader they would have cost one claimed hotkey each.
//
// Attaching also takes vanilla's unbounded ShiftButtonFocus skip loop out of the picture, and
// lets DISABLED controls be announced rather than skipped — a sighted player still sees the
// greyed ИЗМЕНИТЬ. See docs/squad-select-recon.md §4 and §7.

constexpr const char* kSquadReaderClass = "X2AccessSquadReader";

// A card's spoken context line — what the announcer reads when focus ENTERS the card, and stays
// quiet about while moving within it.
//
// ⛔ The four screen-wide labels (edit / dismiss / promote / select-unit) live on the MISSION
// record, not the card: they are class defaults, identical for every card, and sending them six
// times over would be six copies of the same string per keypress. Looking them up on the card is
// what silently dropped the Edit, Dismiss and Promote nodes entirely — SquadControlLabel returned
// "" and the build skips an unlabelled node, so a whole live run of the screen offered a weapon
// and its utility slots and nothing else.
std::string SquadCardContext(const WireRecord& card, const WireRecord& mission, int visualIndex)
{
    const std::string locked = RecField(card, "locked");
    if (!locked.empty())
        return locked;
    if (!RecField(card, "empty").empty())
        return RecField(mission, "selectunit");

    // Reading order is the card's own top-to-bottom order, with the two icon-only markers last:
    // they qualify the soldier rather than identify them.
    std::string line = JoinParts(card, {"rank", "name", "nick", "class", "hp", "will", "psi",
                                           "faction", "bond"});
    if (line.empty())
        line = Vocab::SoldierFallback + (" " + std::to_string(visualIndex + 1));
    return line;
}

// The spoken label for one card control. The words are the companion's; which controls EXIST is
// native's read plus the companion's flags, and the two are joined here.
std::string SquadControlLabel(const WireRecord& card, const WireRecord& mission,
    const GameUI::SquadControl& control)
{
    switch (control.button) {
    case GameUI::SquadButton::Promote:
        return RecField(mission, "promotelabel");
    case GameUI::SquadButton::Edit:
        return RecField(mission, "edit");
    case GameUI::SquadButton::Dismiss:
        return RecField(mission, "dismiss");
    case GameUI::SquadButton::WeaponPrime:
        return JoinPhrases(RecField(card, "weaponlabel"), RecField(card, "weapon"));
    case GameUI::SquadButton::WeaponHeavy:
        return JoinPhrases(RecField(card, "heavylabel"), RecField(card, "heavy"));
    case GameUI::SquadButton::Utility: {
        // Positional: `util` is emitted once per widget INCLUDING the empty ones, so this index
        // and the companion's are the same count. When even that is silent the slot is locked,
        // and its own tooltip — the reason the game gives — is added as a Reason part below.
        const std::vector<std::string> slots = RecFieldAll(card, "util");
        const int index = control.utilityIndex;
        if (index >= 0 && index < static_cast<int>(slots.size()) && !slots[static_cast<size_t>(index)].empty())
            return slots[static_cast<size_t>(index)];
        return control.tooltip.empty() ? std::string(Vocab::UtilitySlotFallback) : control.tooltip;
    }
    case GameUI::SquadButton::Bond:
        // The icon's own tooltip IS its name here ("SOLDIER BOND" / the bondmate's), which keeps
        // this node localized without a word of ours; the card's `bond` line carries the state.
        return control.tooltip;
    default:
        return std::string();
    }
}

// Where Left/Right land when leaving card `from` in direction `step`: the same control ROW in the
// nearest card that has one, clamped to its last control. Cards are ragged — a Reaper has one
// utility slot where a Grenadier has three, and only some soldiers can be promoted — so a plain
// index would fall off the end of the short ones.
ControlId SquadNeighbour(const std::vector<std::vector<ControlId>>& columns, size_t from,
    int step, size_t row)
{
    for (int c = static_cast<int>(from) + step; c >= 0 && c < static_cast<int>(columns.size());
        c += step) {
        const std::vector<ControlId>& col = columns[static_cast<size_t>(c)];
        if (col.empty())
            continue;
        return col[row < col.size() ? row : col.size() - 1];
    }
    return columns[from][row]; // no card that way: a self-edge, which KeyGraph::Move reads as a wall
}

// A card's words, matched on its POSITION in m_kSlotList — the one index both halves walk in the
// same order, native through TakeListItemsRaw and the companion through GetItem(i).
//
// ⛔ NOT on SlotIndex, which is what this did until 2026-08-23, and not because push order is
// safe: it is because SlotIndex IS NOT UNIQUE. UpdateData returns at `if(bDisabled) return;`
// one line BEFORE it assigns SlotIndex, so every locked "increase squad size" card keeps the
// default 0. Measured live, six cards read 0,1,0,2,3,0 — the two locked cards collided with the
// genuine squad-slot-0 soldier, who took the FIRST match and spent the whole screen announcing
// herself as "увеличьте размер отряда в партизанской школе". The lesson is narrower than "never
// by push order" and outranks it: a field both halves read off the same object is only a KEY if
// the game guarantees it is distinct, and this one is not even always written.
//
// The original concern still holds and is what makes the LIST POSITION the right answer rather
// than a running counter: the companion skips a list entry that is not a UISquadSelect_ListItem
// (`if (Card == none) continue;`) while native walks every item, so a skip must leave a HOLE —
// caught by the warning at the call site — never shift every later card onto the wrong soldier.
// On this screen the wrong soldier owns a DISMISS button.
const WireRecord* FindCardByPosition(const std::vector<const WireRecord*>& cards, int listIndex)
{
    if (listIndex < 0)
        return nullptr;
    for (const WireRecord* rec : cards) {
        const std::string text = RecField(*rec, "pos");
        if (!text.empty() && atoi(text.c_str()) == listIndex)
            return rec;
    }
    return nullptr;
}

// The pad's X, Y, LT and RT on squad select, handed to the screen as the game's own FXS codes
// through its OnUnrealCommand (the input path every mod hook on it sees), so the game's gates stay
// the game's: the objective gate on Build Items, the recovery chamber on Boost, the squad-size gate
// on launch. X is the one with a refusal a sighted player SEES (the launch button greys, its tooltip
// says why), so that state is spoken here from the same button; the game itself only plays a sound.
void SquadSelectPadButton(int cmd)
{
    if (!KeyboardGate::ControllerMode())
        return;
    const GameUI::SquadSelectView view = GameUI::ReadSquadSelect(gScreen);
    if (!view.walkupDone)
        return;
    if (cmd == GameUI::kCmdButtonX && view.launch && view.launchDisabled) {
        std::string line = view.launchTitle;
        AppendPhrase(line, std::string(Vocab::Disabled));
        const std::string reason = GameUI::ReadPanelTooltip(view.launch);
        if (!reason.empty())
            AppendPhrase(line, reason);
        Narrator::Say(Narrator::Channel::Focus, line);
    }
    GameUI::SendScreenCommand(gScreen, cmd);
    LOG_INFO("MenuNavigator: squad select pad command %d sent", cmd);
}

std::unique_ptr<GraphRender> BuildSquadSelect()
{
    GameUI::SquadSelectView view = GameUI::ReadSquadSelect(gScreen);
    // ⛔ Before the walk-up matinee fires PreM_LineupUI the screen is hidden AND deaf —
    // OnUnrealCommand returns early on !bReceivedWalkupEvent — and the cards are still being
    // filled. Refusing to build here is what keeps the layer from narrating a screen the player
    // cannot see yet (recon §5).
    if (!view.walkupDone || view.slots.empty())
        return nullptr;

    const std::vector<WireRecord> words = FetchCompanionRecords(kSquadReaderClass, "DescribeSquad");
    const WireRecord* mission = nullptr;
    std::vector<const WireRecord*> cards;
    for (const WireRecord& rec : words) {
        const std::string kind = RecField(rec, "kind");
        if (kind == "mission" && !mission)
            mission = &rec;
        else if (kind == "card")
            cards.push_back(&rec);
    }
    static const WireRecord kEmptyRecord;
    const WireRecord* missionRec = mission ? mission : &kEmptyRecord;

    GraphBuilder b(&gState.Expanded);

    // ---- the mission header: read by nobody today, because no focus goes there ----
    if (mission) {
        b.BeginStop("mission");
        b.SetRegion("mission");
        // Label and value both come from the game. Ours used to be English constants, which read
        // "objective, Уничтожить передатчик" — a mixed-language line three words from the game's
        // own word for it, the same defect the tutorial vocabulary table exists to prevent.
        struct HeaderField {
            const char* key;
            const char* labelKey;
        };
        static constexpr HeaderField kHeader[] = {
            {"op", nullptr},
            {"squadsize", "squadlabel"},
            {"objective", "objlabel"},
            {"difficulty", "difflabel"},
            {"rewards", "rewlabel"},
            {"sitrep", nullptr},
            {"sitrepdesc", nullptr},
        };
        for (const HeaderField& h : kHeader) {
            const std::string value = RecField(*mission, h.key);
            if (value.empty())
                continue;
            const std::string label = h.labelKey ? RecField(*mission, h.labelKey) : std::string();
            // The game's own captions — "ЗАДАЧИ:" and friends already carry their colon, which
            // is exactly the shape AppendPhrase exists for.
            const std::string text = JoinPhrases(label, value);
            b.AddLabel(ControlId::Structural(std::string("squad/mission/") + h.key),
                [text]() { return text; });
        }
    }

    // ---- the cards, in the screen's own visual order ----
    //
    // ARROW MODEL, and it is the screen's own geometry rather than a convention of ours: the
    // cards sit SIDE BY SIDE and each stacks its controls vertically, so Up/Down walks one
    // soldier's card and Left/Right steps to the soldier beside them at the same height. Every
    // edge below is wired EXPLICITLY (raw edges are applied after the menu pass, so they win):
    // the builder's automatic single-item chain would have run Down straight out of one card and
    // into the next, which reads as one long list and loses the column the screen actually draws.
    // A direction with nowhere to go points at ITSELF — KeyGraph::Move treats dest == node as a
    // wall and stays put, which is how a card's top and bottom stop without wrapping.
    b.BeginStop("squad");
    b.SetRegion("squad");
    std::vector<std::vector<ControlId>> columns(view.slots.size());
    for (size_t i = 0; i < view.slots.size(); i++) {
        const GameUI::SquadSlot& slot = view.slots[i];
        const WireRecord* cardRec = FindCardByPosition(cards, static_cast<int>(i));
        if (!cardRec && !cards.empty()) {
            // Both halves walk the same list in the same order, so a miss means the companion
            // skipped that entry — the hole the position key exists to leave visible. Say so once
            // instead of quietly reading the card as an unnamed soldier.
            static int sWarned = 0;
            if (sWarned++ < 3)
                LOG_WARN("MenuNavigator: squad select — no card record at position %zu of %zu"
                    " (slot %d)", i, cards.size(), slot.slotIndex);
        }
        const WireRecord& card = cardRec ? *cardRec : kEmptyRecord;
        const int visual = static_cast<int>(i);

        // A pure-structure parent: never navigable, announced when focus enters the card from
        // outside and silent while moving within it. This is where the soldier is named, so the
        // controls under it can be as short as "primary weapon, Shotgun" — and with Left/Right
        // crossing cards, it is what makes each step across say who you landed on.
        //
        // ⛔ The position spoken is the SLOT's place in the squad ("2 of 6"), carried by this
        // context. Left to the default, every control under it read its place among the card's
        // OWN controls — "1 of 6" on every soldier, a count of buttons — so children are told not
        // to stamp one (the briefing contexts' rule).
        const std::string cardHeading = JoinPhrases(SquadCardContext(card, *missionRec, visual),
            Vocab::Position(visual + 1, static_cast<int>(view.slots.size())));
        b.PushContext(cardHeading, "", /*positions*/ false);

        // An empty or locked card holds no controls a sighted player can use either; its one
        // node IS the card, and activating it opens the soldier picker.
        //
        // ⛔ Emptiness is the COMPANION's answer (the unit ref behind the card), never
        // `slot.controls.empty()`. An unmanned card keeps every widget it was built with — live
        // 2026-08-23 the "ВЫБРАТЬ БОЙЦА" card still owned a two-item UtilitySlots list under a
        // hidden parent — so native reports controls for it and this branch never fired. The card
        // was built as an ordinary one whose first node is EDIT, and Edit on an empty slot falls
        // straight through `if( XComHQ.Squad[...].ObjectID > 0 )` and does nothing: the player
        // heard "ВЫБРАТЬ БОЙЦА, ИЗМЕНИТЬ" and could not put a soldier on the mission at all.
        // A widget tree cannot answer "is anyone standing here"; only the unit ref can.
        const bool cardEmpty = !RecField(card, "empty").empty();
        if (slot.controls.empty() || cardEmpty) {
            ControlId id = ControlId::Referenced(slot.handle, "squad/card/" + std::to_string(i));
            columns[i].push_back(id);
            gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [visual]() {
                GameUI::SquadControl none;
                GameUI::SetSquadSelectFocus(gScreen, visual, none);
            }};
            NodeVtable vt;
            vt.Type = &ButtonType();
            // The same words as the heading above, so the announcer's duplicate rule folds the two
            // into one reading, position included.
            const std::string& label = cardHeading;
            vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            if (!slot.locked) {
                vt.OnActivate = [visual]() {
                    GameUI::SquadSelectView v = GameUI::ReadSquadSelect(gScreen);
                    if (visual < static_cast<int>(v.slots.size())) {
                        GameUI::SquadControl pick;
                        // OnClickedSelectUnitButton — the empty card's own click, and the only
                        // handler that opens UIPersonnel_SquadSelect. Edit sat here and was a
                        // no-op on an unmanned slot; see the note above the branch.
                        pick.button = GameUI::SquadButton::SelectUnit;
                        GameUI::ActivateSquadControl(gScreen, v.slots[visual], pick);
                    }
                };
            }
            b.AddItem(std::move(id), std::move(vt));
            b.PopContext();
            continue;
        }

        // Promote, the heavy weapon and the bond icon are emitted HERE rather than by native:
        // their widgets are hidden (or inert) when the soldier has none, and only the unit state
        // knows which — so the companion's flags decide, and the order stays the card's own
        // top-to-bottom order (ESquadSelectButton's declaration order).
        std::vector<GameUI::SquadControl> controls;
        if (!RecField(card, "promote").empty()) {
            GameUI::SquadControl promote;
            promote.handle = slot.handle;
            promote.button = GameUI::SquadButton::Promote;
            controls.push_back(promote);
        }
        for (const GameUI::SquadControl& c : slot.controls) {
            controls.push_back(c);
            // The heavy weapon sits between the primary and the utility row on the card.
            if (c.button == GameUI::SquadButton::WeaponPrime && !RecField(card, "heavy").empty()) {
                GameUI::SquadControl heavy;
                heavy.handle = slot.handle;
                heavy.button = GameUI::SquadButton::WeaponHeavy;
                controls.push_back(heavy);
            }
        }
        if (!RecField(card, "canbond").empty() && slot.bondIcon) {
            GameUI::SquadControl bond;
            bond.handle = slot.handle;
            bond.button = GameUI::SquadButton::Bond;
            bond.tooltip = GameUI::ReadPanelTooltip(slot.bondIcon);
            controls.push_back(bond);
        }

        for (size_t c = 0; c < controls.size(); c++) {
            const GameUI::SquadControl& control = controls[c];
            const std::string label = SquadControlLabel(card, *missionRec, control);
            if (label.empty())
                continue;

            ControlId id = ControlId::Structural(
                "squad/card/" + std::to_string(i) + "/"
                + std::to_string(static_cast<int>(control.button)) + "/"
                + std::to_string(control.utilityIndex));
            columns[i].push_back(id);
            gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [visual, control]() {
                GameUI::SetSquadSelectFocus(gScreen, visual, control);
            }};

            NodeVtable vt;
            vt.Type = &ButtonType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            if (control.button == GameUI::SquadButton::Bond) {
                // The icon's tooltip named the control; the card's own line says what state it
                // is in ("bond level 1, bondmate on the squad"), which is what the icon draws.
                const std::string state = RecField(card, "bond");
                if (!state.empty()) {
                    vt.Announcements.emplace_back(NodeAnnouncement::Static(state));
                    vt.Announcements.back().Kind = AnnouncementKinds::Value;
                }
            }
            if (control.disabled) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
                vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
                // Why the game refuses, in the game's own words — the padlock's hover text. The
                // label already IS the tooltip when nothing else named the slot, so this only
                // speaks when it adds something.
                if (!control.tooltip.empty() && control.tooltip != label) {
                    vt.Announcements.emplace_back(NodeAnnouncement::Static(control.tooltip));
                    vt.Announcements.back().Kind = AnnouncementKinds::Reason;
                }
            }
            // Space / Y re-reads the soldier the control belongs to - the card heading, which
            // is otherwise spoken only on entering the card.
            vt.OnTooltip = [cardHeading]() { Narrator::Say(Narrator::Channel::Aid, cardHeading); };
            if (!control.disabled) {
                // Re-read the screen at activation: the handler runs from the input drain, a
                // frame or more after this render, and the cards are rebuilt on every change.
                const std::string pressedKey = id.StructuralKey;
                const bool isDismiss = control.button == GameUI::SquadButton::Dismiss;
                vt.OnActivate = [visual, control, pressedKey, isDismiss]() {
                    GameUI::SquadSelectView v = GameUI::ReadSquadSelect(gScreen);
                    if (visual < static_cast<int>(v.slots.size()))
                        GameUI::ActivateSquadControl(gScreen, v.slots[visual], control);
                    // NS-095: Remove empties the card IN PLACE (OnClickedDismissButton rebuilds the
                    // list item synchronously), so the pressed key vanishes from the next render and
                    // the kernel used to park focus on the neighbour. Suggest the pressed key: a
                    // refused Remove still finds it, a real one falls back through the key's family
                    // (KeyGraph::Reconcile) to this slot's own "squad/card/N" node, "Select soldier".
                    if (isDismiss)
                        gState.NextSuggestedMove = ControlId::Structural(pressedKey);
                };
            }
            b.AddItem(std::move(id), std::move(vt));
        }

        // The tired warning belongs to the CARD, not to any one control: CreateFlyoverTooltip
        // sets bHasTooltip only at eMentalState_Tired, so this line exists exactly when a mouse
        // player has one to hover. It rides as a read-only tail node so it can be reached without
        // the header repeating it on every step within the card.
        if (!slot.tooltip.empty()) {
            const std::string warn = slot.tooltip;
            ControlId id = ControlId::Structural("squad/card/" + std::to_string(i) + "/tired");
            columns[i].push_back(id);
            b.AddLabel(id, [warn]() { return warn; });
        }
        b.PopContext();
    }

    // Up/Down inside one card, Left/Right across the strip — see the note above the loop.
    for (size_t c = 0; c < columns.size(); c++) {
        for (size_t r = 0; r < columns[c].size(); r++) {
            const ControlId& here = columns[c][r];
            b.Connect(here, GraphDir::Up, columns[c][r > 0 ? r - 1 : r]);
            b.Connect(here, GraphDir::Down, columns[c][r + 1 < columns[c].size() ? r + 1 : r]);
            b.Connect(here, GraphDir::Left, SquadNeighbour(columns, c, -1, r));
            b.Connect(here, GraphDir::Right, SquadNeighbour(columns, c, 1, r));
        }
    }

    // ---- the actions a mouse player clicks and a keyboard player cannot reach ----
    b.BeginStop("actions");
    b.SetRegion("actions");
    if (view.launch) {
        ControlId id = ControlId::Referenced(view.launch, "squad/launch");
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(view.launchTitle));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (view.launchDisabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            // The game's own refusal text — "not enough soldiers", or whatever the mission's
            // CanLaunchMission complains about — read from the tooltip a mouse player hovers.
            const std::string reason = GameUI::ReadPanelTooltip(view.launch);
            if (!reason.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }
        } else {
            // Through the button's own Click(), so OnLaunchMission runs with every side effect
            // the game expects (hidden soldiers added, psi training paused, bLaunched set, the
            // departure cinematic started).
            vt.OnActivate = []() {
                GameUI::SquadSelectView v = GameUI::ReadSquadSelect(gScreen);
                if (v.launch)
                    GameUI::ClickButton(v.launch);
            };
        }
        b.AddItem(std::move(id), std::move(vt));
    }
    for (const GameUI::SquadVerb& verb : view.verbs) {
        ControlId id = ControlId::Structural(std::string("squad/verb/") + verb.handler);
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(verb.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        const char* handler = verb.handler;
        vt.OnActivate = [handler]() { GameUI::InvokeScreenVerb(gScreen, handler); };
        b.AddItem(std::move(id), std::move(vt));
    }

    std::unique_ptr<GraphRender> render = b.Build();

    // NS-110: a button the game binds on this screen does what the game says, in controller mode.
    // UISquadSelect.OnUnrealCommand answers X with launch or next squad, Y with Build Items, LT with
    // Manage Equipment and RT with Boost Soldier (UISquadSelect.uc:1702-1754). The Menu layer sends X
    // as Backspace (the focused node's secondary) and Y as Space (its tooltip) and hides the real
    // buttons, so on EVERY node X and Y are the game's: Backspace and Space run the game's own
    // command through the screen's input path. LT and RT arrive as PageUp / PageDown, which the
    // claims in menu_navigator.cpp hand to SquadSelectPadTrigger. None of the four handlers reads
    // the focused slot, so there is no selection to set first (our focus write-back keeps the
    // screen's own selection matching anyway). What the card's Space did, re-reading the soldier, is
    // keyboard-only now; arriving on the card still names the soldier.
    // Keyboard and mouse mode keep none of this.
    if (render && KeyboardGate::ControllerMode()) {
        for (GraphNode* node : render->Order) {
            if (!node)
                continue;
            node->Vtable.OnSecondary = []() { SquadSelectPadButton(GameUI::kCmdButtonX); };
            node->Vtable.OnTooltip = []() { SquadSelectPadButton(GameUI::kCmdButtonY); };
        }
    }
    return render;
}

std::string SquadSelectName()
{
    // The operation's own name is what a sighted player reads at the top left; the fallback is
    // only for the window between attach and the companion answering.
    std::string name = Vocab::ScreenSquadSelectFallback;
    for (const WireRecord& rec : FetchCompanionRecords(kSquadReaderClass, "DescribeSquad")) {
        if (RecField(rec, "kind") != "mission")
            continue;
        const std::string op = RecField(rec, "op");
        if (!op.empty())
            name = op;
        break;
    }
    // The card keys, said ONCE per attach (the name is spoken on attach, never on a resumed
    // return from the armory or the picker) rather than on every card's focus: help belongs to a
    // keypress or an arrival, not to each step. Worded for the input mode: in controller mode
    // the Menu layer maps A to Enter, Y to Space and RB to Tab (docs/input-map.md).
    AppendPhrase(name, KeyboardGate::ControllerMode() ? std::string(Vocab::SquadCardHintPad)
                                                      : std::string(Vocab::SquadCardHint));
    return name;
}

// ---- after action recipe (UIAfterAction) ----
//
// The post-mission squad walk-up — squad select's sibling in layout and in division of labor
// (docs/after-action-recon.md §6): soldier panels side by side whose words all went into Flash,
// a mission block no focus ever visits, and the screen's main verb (Continue) reachable in
// vanilla only as Escape's side effect or a mouse click on a nav-help button. This is also the
// screen where promotions are SPENT, so the promote node is the whole reason a blind player
// keeps the levels a mission earned. Native reads which card, m_bCanPromote / m_bKIA and the
// two buttons; the companion (X2AccessAfterActionReader) re-derives every word from the
// UnitReference each row retains.

constexpr const char* kAfterActionReaderClass = "X2AccessAfterActionReader";

// A panel's spoken context line — read when focus ENTERS the card, quiet while moving within
// it. Reading order is the panel's own top-to-bottom order: the colored status header (with
// days out), who this is, the two label+value pairs the panel draws, the bars, the markers.
std::string AfterActionCardContext(const WireRecord& card, const WireRecord& mission,
    int visualIndex)
{
    std::string line = JoinParts(card, {"status", "days", "rank", "name", "nick", "class"});
    // ЗАДАНИЙ 4 / УБИТО 5 — the labels are class defaults, identical for every panel, so they
    // ride on the MISSION record (strategy.md's label rule) and join their values here.
    const std::string missions = RecField(card, "missions");
    if (!missions.empty())
        line = JoinPhrases(line, JoinPhrases(RecField(mission, "missionslabel"), missions));
    const std::string kills = RecField(card, "kills");
    if (!kills.empty())
        line = JoinPhrases(line, JoinPhrases(RecField(mission, "killslabel"), kills));
    line = JoinPhrases(line, JoinParts(card, {"hp", "will", "psi", "cohesion", "bond"}));
    if (line.empty())
        line = Vocab::SoldierFallback + (" " + std::to_string(visualIndex + 1));
    return line;
}

std::unique_ptr<GraphRender> BuildAfterAction()
{
    GameUI::AfterActionView view = GameUI::ReadAfterAction(gScreen);
    // ⛔ Before PostM_ShowSoldierHUD the panels are hidden for the fly-in matinee and the screen
    // swallows every key. Refusing to build keeps the layer from narrating a screen the player
    // cannot see yet — squad select's walk-up gate, same shape (recon §5).
    if (!view.hudShown || view.slots.empty())
        return nullptr;

    const std::vector<WireRecord> words
        = FetchCompanionRecords(kAfterActionReaderClass, "DescribeAfterAction");
    const WireRecord* mission = FindRecord(words, "mission");
    std::vector<const WireRecord*> cards;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "card")
            cards.push_back(&rec);
    }
    static const WireRecord kEmptyRecord;
    const WireRecord* missionRec = mission ? mission : &kEmptyRecord;

    GraphBuilder b(&gState.Expanded);

    // ---- the mission block: the top-left words no focus visits ----
    if (mission) {
        b.BeginStop("mission");
        b.SetRegion("mission");
        const std::string op = RecField(*mission, "op");
        if (!op.empty())
            b.AddLabel(ControlId::Structural("afteraction/mission/op"), [op]() { return op; });
        const std::string objective
            = JoinPhrases(RecField(*mission, "objlabel"), RecField(*mission, "objective"));
        if (!objective.empty()) {
            b.AddLabel(ControlId::Structural("afteraction/mission/objective"),
                [objective]() { return objective; });
        }
    }

    // ---- the soldier panels, in the list's own order (== visual left-to-right) ----
    //
    // Same arrow model as squad select, for the same geometric reason: panels sit SIDE BY SIDE
    // and stack their (at most two) controls vertically, so Up/Down walks one soldier's panel
    // and Left/Right steps to the soldier beside them, clamped to ragged columns, with explicit
    // self-edge walls at the ends.
    b.BeginStop("squad");
    b.SetRegion("squad");
    std::vector<std::vector<ControlId>> columns(view.slots.size());
    for (size_t i = 0; i < view.slots.size(); i++) {
        const GameUI::AfterActionSlot& slot = view.slots[i];
        const WireRecord* cardRec = FindCardByPosition(cards, static_cast<int>(i));
        if (!cardRec && !cards.empty()) {
            // Both halves walk the same list in the same order, so a miss means the companion
            // skipped this entry — the hole the position key exists to leave visible.
            static int sWarned = 0;
            if (sWarned++ < 3)
                LOG_WARN("MenuNavigator: after action — no card record at position %zu of %zu",
                    i, cards.size());
        }
        const WireRecord& card = cardRec ? *cardRec : kEmptyRecord;
        const int visual = static_cast<int>(i);

        // The soldier is named by the pure-structure parent; the controls under it stay short.
        b.PushContext(AfterActionCardContext(card, *missionRec, visual));

        // Promote and Memorialize are the SAME widget with the delegate swapped; m_bKIA decides
        // which verb it means. Both flags are the screen's own cached answers, read natively.
        if (slot.promoteButton && (slot.canPromote || slot.kia)) {
            const GameUI::AfterActionControl control = slot.kia
                ? GameUI::AfterActionControl::Memorial
                : GameUI::AfterActionControl::Promote;
            const std::string label
                = RecField(*missionRec, slot.kia ? "memorial" : "promotelabel");
            if (!label.empty()) {
                ControlId id = ControlId::Structural(
                    "afteraction/card/" + std::to_string(i) + "/promote");
                columns[i].push_back(id);
                gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [visual, control]() {
                    GameUI::SetAfterActionFocus(gScreen, visual, control);
                }};
                NodeVtable vt;
                vt.Type = &ButtonType();
                vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
                vt.Announcements.back().Kind = AnnouncementKinds::Label;
                vt.OnActivate = [visual, control]() {
                    GameUI::AfterActionView v = GameUI::ReadAfterAction(gScreen);
                    if (visual < static_cast<int>(v.slots.size()))
                        GameUI::ActivateAfterActionControl(v.slots[visual], control);
                };
                b.AddItem(std::move(id), std::move(vt));
            }
        }

        // The bond icon exists on the companion's say-so — UpdateData parks it at
        // SetBondLevel(-1) for a class that cannot bond and for KIA, and only the unit state
        // knows which. The icon's own tooltip names it (the bondmate's, or the screen's bond
        // title); the card's `bond` line carries the state, unlit state silent.
        if (!RecField(card, "canbond").empty() && slot.bondIcon) {
            const std::string label = GameUI::ReadPanelTooltip(slot.bondIcon);
            if (!label.empty()) {
                ControlId id = ControlId::Structural(
                    "afteraction/card/" + std::to_string(i) + "/bond");
                columns[i].push_back(id);
                gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [visual]() {
                    GameUI::SetAfterActionFocus(gScreen, visual,
                        GameUI::AfterActionControl::Bond);
                }};
                NodeVtable vt;
                vt.Type = &ButtonType();
                vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
                vt.Announcements.back().Kind = AnnouncementKinds::Label;
                const std::string state = RecField(card, "bond");
                if (!state.empty()) {
                    vt.Announcements.emplace_back(NodeAnnouncement::Static(state));
                    vt.Announcements.back().Kind = AnnouncementKinds::Value;
                }
                vt.OnActivate = [visual]() {
                    GameUI::AfterActionView v = GameUI::ReadAfterAction(gScreen);
                    if (visual < static_cast<int>(v.slots.size()))
                        GameUI::ActivateAfterActionControl(v.slots[visual],
                            GameUI::AfterActionControl::Bond);
                };
                b.AddItem(std::move(id), std::move(vt));
            }
        }

        // A panel with no controls at all (cannot promote, cannot bond, not KIA) still gets one
        // read-only node, or the soldier would be unreachable by arrow — a sighted player sees
        // that panel like any other.
        if (columns[i].empty()) {
            ControlId id = ControlId::Referenced(slot.handle,
                "afteraction/card/" + std::to_string(i));
            columns[i].push_back(id);
            gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [visual]() {
                GameUI::SetAfterActionFocus(gScreen, visual,
                    GameUI::AfterActionControl::Promote);
            }};
            const std::string label = AfterActionCardContext(card, *missionRec, visual);
            b.AddLabel(std::move(id), [label]() { return label; });
        }
        b.PopContext();
    }

    // Up/Down inside one panel, Left/Right across the strip — SquadNeighbour clamps to the
    // neighbour's last control and self-edges are walls, exactly as on squad select.
    for (size_t c = 0; c < columns.size(); c++) {
        for (size_t r = 0; r < columns[c].size(); r++) {
            const ControlId& here = columns[c][r];
            b.Connect(here, GraphDir::Up, columns[c][r > 0 ? r - 1 : r]);
            b.Connect(here, GraphDir::Down, columns[c][r + 1 < columns[c].size() ? r + 1 : r]);
            b.Connect(here, GraphDir::Left, SquadNeighbour(columns, c, -1, r));
            b.Connect(here, GraphDir::Right, SquadNeighbour(columns, c, 1, r));
        }
    }

    // ---- Continue: vanilla offers it as Escape's side effect and a mouse-only button ----
    b.BeginStop("actions");
    b.SetRegion("actions");
    {
        std::string label = RecField(*missionRec, "continue");
        if (label.empty())
            label = Vocab::AfterActionContinueFallback();
        ControlId id = ControlId::Structural("afteraction/continue");
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // The screen's own zero-param handler — the same one Escape and the nav-help button
        // reach — so the After Action state, the exit cinematic and the loot screen all follow.
        // The hudShown gate above stands in for the input handler's own flag check, which
        // OnContinue itself does not repeat.
        vt.OnActivate = []() {
            if (gScreen)
                GameUI::InvokeScreenVerb(gScreen, "OnContinue");
        };
        b.AddItem(std::move(id), std::move(vt));
    }

    return b.Build();
}

std::string AfterActionName()
{
    // The header a sighted player reads top-left ("РЕЗУЛЬТАТЫ ЗАДАНИЯ") plus the operation's
    // own name; the fallback covers only the window between attach and the companion answering.
    for (const WireRecord& rec
        : FetchCompanionRecords(kAfterActionReaderClass, "DescribeAfterAction")) {
        if (RecField(rec, "kind") != "mission")
            continue;
        const std::string name
            = JoinPhrases(RecField(rec, "header"), RecField(rec, "op"));
        if (!name.empty())
            return name;
        break;
    }
    return Vocab::ScreenAfterActionFallback;
}

// ---- armory loadout recipe (UIArmory_Loadout) ----
//
// The screen squad select hands the player to, and until now the only one in that flow with no
// reader at all: a live session equipped a medikit here with FIVE Escapes and two Enters and zero
// feedback of any kind (2026-08-21), which is what made a correct squad-select readout look like
// a stale one.
//
// Unlike squad select this is mostly a READER, for the same reason the ant farm is: every
// UIArmory_LoadoutItem RETAINS its words. What the companion adds is only what the screen
// computes and discards — the localized count sentence, the refusal behind a greyed row, the
// hover tooltip's stat block, and what equipping a candidate would change.
//
// ⛔ Only ONE list is navigable at a time. ChangeActiveList calls DisableNavigation() on the
// other, so the active list is the focusable stop and the equipped list becomes a READ-ONLY
// mirror while the locker is open — which is exactly what stays on screen, since "openList" only
// slides it aside. Writing a selection into a list the game has switched off is how the two
// models drift apart, so the mirror gets no focus write-back and no activation.
constexpr const char* kLoadoutReaderClass = "X2AccessLoadoutReader";

// An equipped row reads "SLOT, item"; a locker row has no slot label and reads as the item alone.
// An empty slot says so rather than leaving the slot name to stand on its own, which would sound
// identical to a filled slot whose item we failed to resolve.
std::string LoadoutRowLabel(const GameUI::LoadoutRow& row)
{
    if (row.title.empty()) {
        if (row.slotLabel.empty())
            return std::string();
        return JoinPhrases(row.slotLabel, Vocab::LoadoutEmptySlot);
    }
    return JoinPhrases(row.slotLabel, row.title);
}

std::unique_ptr<GraphRender> BuildArmoryLoadout()
{
    GameUI::LoadoutView view = GameUI::ReadArmoryLoadout(gScreen);
    if (!view.valid)
        return nullptr; // InitArmory has not run PopulateData yet — treated as "closed"

    const std::vector<WireRecord> words
        = FetchCompanionRecords(kLoadoutReaderClass, "DescribeLoadout");
    static const WireRecord kEmptyRecord;
    const WireRecord* head = &kEmptyRecord;
    std::vector<const WireRecord*> eqWords, lkWords;
    for (const WireRecord& rec : words) {
        const std::string kind = RecField(rec, "kind");
        if (kind == "header" && head == &kEmptyRecord)
            head = &rec;
        else if (kind == "row")
            (RecField(rec, "list") == "lk" ? lkWords : eqWords).push_back(&rec);
    }
    const bool lockerActive = view.active == GameUI::LoadoutList::Locker;
    const std::vector<const WireRecord*>& activeWords = lockerActive ? lkWords : eqWords;

    // ⛔ Opening the locker (A) and closing it (B) swaps WHICH list holds the keyboard, and both
    // lists number their rows from 0 — with one key per row index the focused identity never
    // changed, so the differ and the post-activation check both judged "nothing moved" and the
    // swap went unspoken. Two halves: the row keys carry the list (below), and the swap clears
    // the cursor so the reconcile lands on the START node, the game's own selected row of the
    // list now in play, which the announcer then reads in full. The statics compare only the
    // screen pointer and a flag.
    static void* sListScreen = nullptr;
    static bool sListLocker = false;
    if (sListScreen == gScreen && sListLocker != lockerActive)
        gState.CurKey = ControlId();
    sListScreen = gScreen;
    sListLocker = lockerActive;
    const char* listTag = lockerActive ? "lk/" : "eq/";

    GraphBuilder b;

    // ---- who this is: three lines no focus visits on mouse+keyboard ----
    b.BeginStop("soldier");
    b.SetRegion("soldier");
    for (const char* key : {"who", "status", "stats"}) {
        const std::string text = RecField(*head, key);
        if (text.empty())
            continue;
        b.AddLabel(ControlId::Structural(std::string("loadout/soldier/") + key),
            [text]() { return text; });
    }

    // ---- the list the game is actually driving ----
    b.BeginStop("items");
    b.SetRegion("items");
    const std::string listTitle = lockerActive ? view.lockerTitle : view.inventoryTitle;
    if (!listTitle.empty())
        b.PushContext(listTitle);
    for (size_t i = 0; i < view.rows.size(); i++) {
        const GameUI::LoadoutRow& row = view.rows[i];
        const WireRecord& rec = i < activeWords.size() ? *activeWords[i] : kEmptyRecord;
        const std::string label = LoadoutRowLabel(row);
        if (label.empty() || !row.handle)
            continue;

        ControlId id = ControlId::Referenced(row.handle,
            std::string("loadout/row/") + listTag + std::to_string(i));
        const int index = static_cast<int>(i);
        gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false,
            [index]() { GameUI::SetLoadoutSelection(gScreen, index); }};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (row.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            // The refusal in the game's own words. `disabledText` is declared on the row and
            // never assigned — SetDisabled queues the reason straight into Flash — so this is
            // the companion asking the screen the same question it asked itself.
            const std::string reason = RecField(rec, "reason");
            if (!reason.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }
        }
        // How many the inventory holds, and — for a locker row — what equipping it would change.
        // The delta rides the ROW rather than the soldier header because our focus write-back
        // lands AFTER the render that announces, so a header-sourced one would always be a row
        // behind.
        std::string value = row.infinite ? std::string() : RecField(rec, "count");
        AppendPhrase(value, RecField(rec, "delta"));
        if (!value.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(value));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        // Space: the hover tooltip a mouse player gets and a keyboard player never can —
        // DelayedShowTooltip is called only under `ISCONTROLLERACTIVE.
        const std::string detail = RecField(rec, "detail");
        if (!detail.empty())
            vt.OnTooltip = [detail]() { Narrator::Say(Narrator::Channel::Aid, detail); };
        if (!row.disabled) {
            // Selection FIRST, then OnAccept — it reads ActiveList.SelectedIndex and ignores
            // everything else, so a one-frame disagreement equips the wrong item.
            vt.OnActivate = [index]() {
                if (GameUI::SetLoadoutSelection(gScreen, index))
                    GameUI::ActivateLoadoutSelection(gScreen);
            };
        }
        if (index == view.selectedRow)
            b.SetStart(id);
        b.AddItem(std::move(id), std::move(vt));
    }
    if (!listTitle.empty())
        b.PopContext();

    // ---- what the soldier is still wearing, while the locker is open ----
    if (lockerActive && !view.equipped.empty()) {
        b.BeginStop("equipped");
        b.SetRegion("equipped");
        if (!view.inventoryTitle.empty())
            b.PushContext(view.inventoryTitle);
        for (size_t i = 0; i < view.equipped.size(); i++) {
            const std::string label = LoadoutRowLabel(view.equipped[i]);
            if (label.empty())
                continue;
            b.AddLabel(ControlId::Structural("loadout/eq/" + std::to_string(i)),
                [label]() { return label; });
        }
        if (!view.inventoryTitle.empty())
            b.PopContext();
    }

    // ---- the verbs a keyboard cannot reach ----
    //
    // All four are nav-help entries: UpdateNavHelp registers them with mouse handlers, and
    // OnUnrealCommand maps them to CONTROLLER trigger codes (FXS_BUTTON_LTRIGGER / RTRIGGER / R3,
    // and FXS_BUTTON_X for the clear). None of those is a key a mouse+keyboard player has.
    b.BeginStop("actions");
    b.SetRegion("actions");
    if (!lockerActive && view.selectedRow >= 0
        && view.selectedRow < static_cast<int>(view.rows.size())
        && view.rows[static_cast<size_t>(view.selectedRow)].canBeCleared
        && !view.makeAvailable.empty()) {
        // Keyed to the SELECTION rather than carried on the row, exactly as
        // UpdateNavHelp_LoadoutItem shows it: the nav help offers "make available" only while the
        // selected equipped item bCanBeCleared, and it acts on that item.
        const std::string label = JoinPhrases(view.makeAvailable,
            LoadoutRowLabel(view.rows[static_cast<size_t>(view.selectedRow)]));
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = []() {
            GameUI::LoadoutView v = GameUI::ReadArmoryLoadout(gScreen);
            if (v.valid && v.selectedRow >= 0
                && v.selectedRow < static_cast<int>(v.rows.size()))
                GameUI::ClearLoadoutRow(v.rows[static_cast<size_t>(v.selectedRow)]);
        };
        b.AddItem(ControlId::Structural("loadout/clear"), std::move(vt));
    }

    struct StripVerb {
        const char* labelKey;
        const char* handler;
        bool spent;
        const std::string* tip;
        const std::string* tipSpent;
    };
    const StripVerb kStrip[] = {
        {"stripitems", "OnStripItems", view.itemsStripped, &view.tipStripItems,
            &view.tipStripItemsOff},
        {"stripweapons", "OnStripWeapons", view.weaponsStripped, &view.tipStripWeapons,
            &view.tipStripWeaponsOff},
        {"stripgear", "OnStripGear", view.gearStripped, &view.tipStripGear, &view.tipStripGearOff},
    };
    for (const StripVerb& verb : kStrip) {
        const std::string label = RecField(*head, verb.labelKey);
        if (label.empty())
            continue;
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (verb.spent) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        const std::string tip = verb.spent ? *verb.tipSpent : *verb.tip;
        if (!tip.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(tip));
            vt.Announcements.back().Kind = AnnouncementKinds::Reason;
        }
        if (!verb.spent) {
            const char* handler = verb.handler;
            vt.OnActivate = [handler]() { GameUI::InvokeScreenVerb(gScreen, handler); };
        }
        b.AddItem(ControlId::Structural(std::string("loadout/verb/") + verb.handler),
            std::move(vt));
    }

    return b.Build();
}

std::string ArmoryLoadoutName()
{
    // Whose loadout, which is the question two screens of arrowing makes urgent; the panel
    // heading is the fallback for the window between attach and the companion answering.
    for (const WireRecord& rec : FetchCompanionRecords(kLoadoutReaderClass, "DescribeLoadout")) {
        if (RecField(rec, "kind") != "header")
            continue;
        const std::string who = RecField(rec, "who");
        if (!who.empty())
            return who;
        break;
    }
    GameUI::LoadoutView view = GameUI::ReadArmoryLoadout(gScreen);
    return view.inventoryTitle.empty() ? std::string(Vocab::ScreenLoadoutFallback)
                                       : view.inventoryTitle;
}

// ---- the armory hub (UIArmory_MainMenu) — docs/armory-recon.md §1 ----
//
// The menu between the Armory room and everything a soldier can have done to them. Vanilla's
// keyboard already walks the list and Enters (UIArmory.OnUnrealCommand → OnAccept); what it lacks
// is the words — the header, the description under the list, a greyed row's reason and the whole
// ability panel are Flash pushes — and two verbs: the soldier cycle, which vanilla puts on Tab and
// LeftShift (both the layer's), and the abilities/traits toggle, a nav-help button with no key.
//
// THREE STOPS in the screen's own order: the soldier (a spinner while the game offers the cycle,
// exactly as the bond screen's), the menu rows (label, the "!" badge, the description as a value
// part, a greyed row's reason), and the ability or trait summary with its toggle. Rows are keyed
// on their MCName — the Highlander's identity for its eight, and a mod's for any it inserts.

constexpr const char* kArmoryReaderClass = "X2AccessArmoryReader";

// Keyed on the rows and discriminated on the soldier: PopulateData respawns every row on each
// focus return and on each cycle, and a fresh set landing on the old addresses would otherwise
// keep the previous soldier's header.
WireCache gArmoryWords(kArmoryReaderClass, "DescribeArmoryMenu");

const std::vector<WireRecord>& FetchArmoryWords(const GameUI::ArmoryMenuView& view)
{
    return FetchWordsKeyedOnRows(gArmoryWords, view.screen, view.rows, view.unitId);
}

const WireRecord* FindArmoryRow(const std::vector<WireRecord>& words, const std::string& key)
{
    if (key.empty())
        return nullptr;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "row" && RecField(rec, "key") == key)
            return &rec;
    }
    return nullptr;
}

std::string ArmorySoldierLine(const std::vector<WireRecord>& words)
{
    const WireRecord* header = FindRecord(words, "header");
    return header ? RecField(*header, "who") : std::string();
}

std::unique_ptr<GraphRender> BuildArmoryMenu()
{
    const GameUI::ArmoryMenuView view = GameUI::ReadArmoryMenu(gScreen);
    const std::vector<WireRecord>& words = FetchArmoryWords(view);
    const WireRecord* header = FindRecord(words, "header");
    const bool canCycle = header && RecField(*header, "cycle") == "1";

    GraphBuilder b;

    // ---- who this is: the header no focus visits on mouse+keyboard ----
    b.BeginStop("soldier");
    b.PushContext("", "", /*positions*/ false);
    {
        std::string line = ArmorySoldierLine(words);
        if (line.empty())
            line = Vocab::SoldierFallback;
        NodeVtable vt;
        vt.Type = canCycle ? &SpinnerType() : &TextType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(line));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (canCycle) {
            // NextSoldier/PrevSoldier through the companion, behind the screen's own gate; the
            // rows respawn, so the verb helper's invalidation is what makes the re-read fresh.
            vt.OnAdjust = [](int sign, bool) {
                CallCompanionVerb(gArmoryWords, kArmoryReaderClass, "CycleArmorySoldier",
                    sign > 0 ? 1 : -1);
            };
            vt.StateText = []() {
                return ArmorySoldierLine(FetchArmoryWords(GameUI::ReadArmoryMenu(gScreen)));
            };
        }
        b.AddItem(ControlId::Structural("armory/soldier"), std::move(vt));
    }
    if (header) {
        for (const char* key : {"status", "stats", "bond", "intel", "ap"}) {
            const std::string text = RecField(*header, key);
            if (text.empty())
                continue;
            b.AddLabel(ControlId::Structural(std::string("armory/header/") + key),
                [text]() { return text; });
        }
    }
    b.PopContext();

    // ---- the menu ----
    b.BeginStop("menu");
    ControlId start;
    bool haveStart = false;
    for (const GameUI::ArmoryMenuRow& row : view.rows) {
        const WireRecord* rec = FindArmoryRow(words, row.key);
        std::string label = row.label.empty() ? std::string(Vocab::ArmoryRowFallback) : row.label;
        const int index = row.index;

        // Keyed on the MCName: PopulateData respawns the rows on every focus return, so the
        // pointer changes while the verb does not, and a mod may reorder the list.
        ControlId id = ControlId::Referenced(
            row.handle, "armory/row/" + (row.key.empty() ? std::to_string(index) : row.key));
        gFocus[id.StructuralKey] = FocusTarget{index, nullptr, false, nullptr};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (row.attention) {
            // The "!" badge — a PCS slot to fill, an upgrade to apply, a bond available.
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Attention));
            vt.Announcements.back().Kind = kKindAttention;
        }
        // The description panel under the list, which OnSelectionChanged repaints for the
        // selected row; one line, so it rides the row rather than earning a stop.
        const std::string desc = rec ? RecField(*rec, "desc") : std::string();
        if (!desc.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(desc));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        if (row.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            // The tooltip SetDisabled parked for a mouse player, re-derived by the companion.
            const std::string reason = rec ? RecField(*rec, "reason") : std::string();
            if (!reason.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }
        }
        // Offered even when greyed: OnAccept refuses a disabled row with the game's own sound,
        // where a missing node would refuse it with nothing.
        vt.OnActivate = [index]() {
            GameUI::ActivateArmoryMenuRow(GameUI::ReadArmoryMenu(gScreen), index);
        };
        vt.OnTooltip = ListItemTooltipAction(row.handle);

        if (!haveStart && (index == view.selected || !start.IsValid())) {
            start = id;
            haveStart = index == view.selected;
        }
        b.AddItem(std::move(id), std::move(vt));
    }

    // ---- the ability / trait summary, and its toggle ----
    if (const WireRecord* summary = FindRecord(words, "summary")) {
        b.BeginStop("abilities");
        const std::string title = RecField(*summary, "title");
        if (!title.empty())
            b.PushContext(title, "", /*positions*/ true);
        for (const WireRecord& rec : words) {
            if (RecField(rec, "kind") != "ability")
                continue;
            const std::string name = RecField(rec, "name");
            if (name.empty())
                continue;
            NodeVtable vt;
            vt.Type = &TextType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(name));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            const std::string desc = RecField(rec, "desc");
            if (!desc.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(desc));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            b.AddItem(ControlId::Structural("armory/ability/" + RecField(rec, "index") + "/" + name),
                std::move(vt));
        }
        if (!title.empty())
            b.PopContext();

        // The nav-help toggle (FXS_BUTTON_X on a gamepad, no key at all otherwise), offered
        // exactly when the game offers it — a soldier with a trait to switch to.
        const std::string toggle = RecField(*summary, "toggle");
        if (!toggle.empty()) {
            NodeVtable vt;
            vt.Type = &ButtonType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(toggle));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            vt.OnActivate = []() {
                CallCompanionVerb(gArmoryWords, kArmoryReaderClass, "ToggleArmoryTraits", 0);
            };
            b.AddItem(ControlId::Structural("armory/toggle"), std::move(vt));
        }
    }

    AddResourceStop(b);
    // Land on the menu, where the game itself puts focus (List.Navigator.SelectFirstAvailable).
    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::string ArmoryMenuName()
{
    // Whose armory, as the loadout names itself — the question two screens of arrowing makes
    // urgent.
    const std::string who = ArmorySoldierLine(FetchArmoryWords(GameUI::ReadArmoryMenu(gScreen)));
    return who.empty() ? std::string(Vocab::ScreenArmoryFallback) : who;
}

bool SetArmoryMenuListIndex(void* screen, int index)
{
    return GameUI::SetArmoryMenuSelection(GameUI::ReadArmoryMenu(screen), index);
}

// ---- weapon upgrades (UIArmory_WeaponUpgrade) and the pattern picker — docs/armory-recon.md §2 ----
//
// The loadout's shape over a weapon: ONE of two lists is live (ActiveList), the other a mirror.
// The stops, in the screen's own order: the soldier and the weapon (a spinner while the game
// offers the soldier cycle), the SLOTS list — or, while the picker is open, its read-only mirror
// followed by the UPGRADES list — then the previewed stat block with the description box on top,
// then the customize rows. Enter on a slot opens the picker (the game's own OnAccept); Escape
// backs out of it (the game's own OnCancel, unclaimed); Enter on an upgrade raises the confirm.
//
// The stat block reads at ANNOUNCE time, the commodity card's arrangement: the game repaints it
// on every selection change (PreviewUpgrade) and our write-back is what moves the selection.

constexpr const char* kWeaponUpgradeReaderClass = "X2AccessWeaponUpgradeReader";

// Keyed on both lists' rows, discriminated on the weapon and the SELECTION of the active list —
// the preview is that selection's shadow — with the pane folded into the discriminator so a
// switch that happened to keep every pointer still re-asks.
WireCache gWeaponUpgradeWords(kWeaponUpgradeReaderClass, "DescribeWeaponUpgrade");

const std::vector<WireRecord>& FetchWeaponUpgradeWords(const GameUI::WeaponUpgradeView& view)
{
    std::vector<void*> key;
    key.reserve(view.slots.size() + view.upgrades.size() + view.options.size() + 1);
    for (const GameUI::WeaponUpgradeRow& row : view.slots)
        key.push_back(row.handle);
    for (const GameUI::WeaponUpgradeRow& row : view.upgrades)
        key.push_back(row.handle);
    for (const GameUI::MenuItem& row : view.options)
        key.push_back(row.handle);
    key.push_back(view.screen);
    const long long selected = view.upgradesActive ? view.upgradesSelected : view.slotsSelected;
    const long long extra = (static_cast<long long>(view.weaponId) << 20)
        + (view.upgradesActive ? 1 << 16 : 0) + (selected + 1);
    return gWeaponUpgradeWords.Get(std::move(key), extra);
}

const WireRecord* FindUpgradeRowRec(
    const std::vector<WireRecord>& words, const char* list, int index)
{
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "row" && RecField(rec, "list") == list
            && atoi(RecField(rec, "index").c_str()) == index)
            return &rec;
    }
    return nullptr;
}

std::string WeaponUpgradeHeaderLine(const std::vector<WireRecord>& words, const char* key)
{
    const WireRecord* header = FindRecord(words, "header");
    return header ? RecField(*header, key) : std::string();
}

// One upgrade-list or slot row as a node: title, the effect line, the count sentence, the greyed
// state with its reason.
NodeVtable UpgradeRowVtable(const GameUI::WeaponUpgradeRow& row, const WireRecord* rec, bool live)
{
    NodeVtable vt;
    vt.Type = live ? &ButtonType() : &TextType();
    std::string label = row.title.empty() ? std::string(Vocab::SellItemFallback) : row.title;
    vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    if (!row.subtitle.empty()) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.subtitle));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
    }
    const std::string count = rec ? RecField(*rec, "count") : std::string();
    if (!count.empty()) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(count));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
    }
    if (row.disabled) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
        vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        const std::string reason = rec ? RecField(*rec, "reason") : std::string();
        if (!reason.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
            vt.Announcements.back().Kind = AnnouncementKinds::Reason;
        }
    }
    return vt;
}

std::unique_ptr<GraphRender> BuildWeaponPattern(const GameUI::WeaponUpgradeView& view)
{
    const std::vector<WireRecord>& words = FetchWeaponUpgradeWords(view);
    const WireRecord* trait = FindRecord(words, "trait");

    GraphBuilder b;
    b.BeginStop("options");
    const std::string title = trait ? RecField(*trait, "title") : std::string();
    if (!title.empty())
        b.PushContext(title, "", /*positions*/ true);
    ControlId start;
    for (const GameUI::MenuItem& option : view.options) {
        const int index = option.index;
        ControlId id
            = ControlId::Referenced(option.handle, "pattern/row/" + std::to_string(index));
        gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false,
            [index]() { GameUI::SelectWeaponPattern(GameUI::ReadWeaponUpgrade(gScreen), index); }};
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(
            option.label.empty() ? std::string(Vocab::SellItemFallback) : option.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // The pattern the weapon wears now — where the game lands, and what Escape reverts to.
        if (index == view.startingIndex) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Selected));
            vt.Announcements.back().Kind = AnnouncementKinds::Selected;
        }
        vt.OnActivate = [index]() {
            GameUI::ActivateWeaponPattern(GameUI::ReadWeaponUpgrade(gScreen), index);
        };
        if (index == view.optionsSelected || (!start.IsValid() && index == view.startingIndex))
            start = id;
        b.AddItem(std::move(id), std::move(vt));
    }
    if (!title.empty())
        b.PopContext();
    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::unique_ptr<GraphRender> BuildWeaponUpgrade()
{
    const GameUI::WeaponUpgradeView view = GameUI::ReadWeaponUpgrade(gScreen);
    if (view.trait)
        return BuildWeaponPattern(view);

    const std::vector<WireRecord>& words = FetchWeaponUpgradeWords(view);
    const WireRecord* header = FindRecord(words, "header");
    const bool canCycle = header && RecField(*header, "cycle") == "1";

    GraphBuilder b;

    // ---- the soldier and the weapon ----
    b.BeginStop("weapon");
    b.PushContext("", "", /*positions*/ false);
    {
        std::string who = WeaponUpgradeHeaderLine(words, "who");
        if (who.empty())
            who = Vocab::SoldierFallback;
        NodeVtable vt;
        vt.Type = canCycle ? &SpinnerType() : &TextType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(who));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (canCycle) {
            vt.OnAdjust = [](int sign, bool) {
                CallCompanionVerb(gWeaponUpgradeWords, kWeaponUpgradeReaderClass,
                    "CycleWeaponUpgradeSoldier", sign > 0 ? 1 : -1);
            };
            vt.StateText = []() {
                return WeaponUpgradeHeaderLine(
                    FetchWeaponUpgradeWords(GameUI::ReadWeaponUpgrade(gScreen)), "who");
            };
        }
        b.AddItem(ControlId::Structural("wupgrade/soldier"), std::move(vt));
    }
    for (const char* key : {"weapon", "equipped", "slots"}) {
        const std::string text = WeaponUpgradeHeaderLine(words, key);
        if (!text.empty())
            b.AddLabel(ControlId::Structural(std::string("wupgrade/header/") + key),
                [text]() { return text; });
    }
    b.PopContext();

    ControlId start;

    // ---- the slots: live, or the mirror while the picker is open ----
    b.BeginStop("slots");
    {
        std::string title = WeaponUpgradeHeaderLine(words, "lefttitle");
        if (view.upgradesActive)
            title = JoinPhrases(title, Vocab::WeaponSlotsMirror);
        if (!title.empty())
            b.PushContext(title, "", /*positions*/ true);
        for (const GameUI::WeaponUpgradeRow& row : view.slots) {
            const WireRecord* rec = FindUpgradeRowRec(words, "slots", row.index);
            const int index = row.index;
            ControlId id = ControlId::Referenced(row.handle, "wupgrade/slot/" + std::to_string(index));
            NodeVtable vt = UpgradeRowVtable(row, rec, /*live*/ !view.upgradesActive);
            if (view.upgradesActive) {
                // The slot the picker is open for: the game freezes it (bIsLocked) and every
                // upgrade row previews against it.
                if (row.locked) {
                    vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Selected));
                    vt.Announcements.back().Kind = AnnouncementKinds::Selected;
                }
            } else {
                gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [index]() {
                    GameUI::SelectWeaponUpgradeRow(GameUI::ReadWeaponUpgrade(gScreen),
                        GameUI::WeaponUpgradeList::Slots, index);
                }};
                // The game's own OnItemClicked → ChangeActiveList moves ITS navigator into the
                // picker at once, but our cursor still stands on the slot node (it survives the
                // rebuild as the mirror row), so nothing was spoken and only RB reached the
                // picker. When the picker is up after the press, suggest the row the game
                // selected: the rerender takes it, and the landing speaks the picker's title
                // (SELECT UPGRADE) with that row. A refused press (a disabled slot) leaves the
                // picker closed and nothing is suggested.
                vt.OnActivate = [index]() {
                    GameUI::ActivateWeaponUpgradeRow(GameUI::ReadWeaponUpgrade(gScreen),
                        GameUI::WeaponUpgradeList::Slots, index);
                    const GameUI::WeaponUpgradeView after = GameUI::ReadWeaponUpgrade(gScreen);
                    if (!after.upgradesActive)
                        return;
                    int landOn = -1;
                    for (const GameUI::WeaponUpgradeRow& row : after.upgrades) {
                        if (landOn < 0 || row.index == after.upgradesSelected)
                            landOn = row.index;
                    }
                    gState.NextSuggestedMove = ControlId::Structural(landOn >= 0
                            ? "wupgrade/upgrade/" + std::to_string(landOn)
                            : std::string("wupgrade/upgrades/empty"));
                };
                if (!start.IsValid() && index == view.slotsSelected)
                    start = id;
            }
            b.AddItem(std::move(id), std::move(vt));
        }
        if (!title.empty())
            b.PopContext();
    }

    // ---- the upgrade picker, only while the game shows it ----
    if (view.upgradesActive) {
        b.BeginStop("upgrades");
        const std::string title = WeaponUpgradeHeaderLine(words, "righttitle");
        if (!title.empty())
            b.PushContext(title, "", /*positions*/ true);
        ControlId pickerStart;
        for (const GameUI::WeaponUpgradeRow& row : view.upgrades) {
            const WireRecord* rec = FindUpgradeRowRec(words, "upgrades", row.index);
            const int index = row.index;
            ControlId id
                = ControlId::Referenced(row.handle, "wupgrade/upgrade/" + std::to_string(index));
            gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [index]() {
                GameUI::SelectWeaponUpgradeRow(GameUI::ReadWeaponUpgrade(gScreen),
                    GameUI::WeaponUpgradeList::Upgrades, index);
            }};
            NodeVtable vt = UpgradeRowVtable(row, rec, /*live*/ true);
            // Offered even when greyed: OnItemClicked refuses with the game's own sound.
            vt.OnActivate = [index]() {
                GameUI::ActivateWeaponUpgradeRow(GameUI::ReadWeaponUpgrade(gScreen),
                    GameUI::WeaponUpgradeList::Upgrades, index);
            };
            if (index == view.upgradesSelected || !pickerStart.IsValid())
                pickerStart = id;
            b.AddItem(std::move(id), std::move(vt));
        }
        if (view.upgrades.empty()) {
            // The game's own line — m_strNoUpgradeAvailable is the title above — so the node
            // only gives the player something to stand on and the way back.
            b.AddLabel(ControlId::Structural("wupgrade/upgrades/empty"),
                []() { return std::string(CommodityLeaveHintText()); });
        }
        if (!title.empty())
            b.PopContext();
        // Land in the picker: the game itself moved its navigator there.
        if (pickerStart.IsValid())
            start = pickerStart;
    }

    // ---- the description box and the stat block, previewed for the row under the cursor ----
    {
        bool any = false;
        auto ensure = [&]() {
            if (any)
                return;
            b.BeginStop("stats");
            b.PushContext(Vocab::StopWeaponStats, "", /*positions*/ false);
            any = true;
        };
        // Live readers: the words for THIS render's selection are the fallback, and a fresh
        // fetch answers for wherever the write-back has moved the selection since.
        auto liveField = [](const char* kind, const char* key, int index, std::string fallback) {
            return [kind, key, index, fallback]() {
                const std::vector<WireRecord>& fresh
                    = FetchWeaponUpgradeWords(GameUI::ReadWeaponUpgrade(gScreen));
                for (const WireRecord& rec : fresh) {
                    if (RecField(rec, "kind") != kind)
                        continue;
                    if (index >= 0 && atoi(RecField(rec, "index").c_str()) != index)
                        continue;
                    const std::string text = RecField(rec, key);
                    return text.empty() ? fallback : text;
                }
                return fallback;
            };
        };
        if (const WireRecord* preview = FindRecord(words, "preview")) {
            ensure();
            b.AddLabel(ControlId::Structural("wupgrade/preview/name"),
                liveField("preview", "name", -1, RecField(*preview, "name")));
            b.AddLabel(ControlId::Structural("wupgrade/preview/desc"),
                liveField("preview", "desc", -1, RecField(*preview, "desc")));
        }
        for (const WireRecord& rec : words) {
            if (RecField(rec, "kind") != "stat")
                continue;
            ensure();
            const int index = atoi(RecField(rec, "index").c_str());
            // Label and value as one line — the label already ends in its own colon where the
            // game gives it one, and AppendPhrase answers that with a plain space.
            std::string fallback = JoinPhrases(RecField(rec, "label"), RecField(rec, "value"));
            b.AddLabel(ControlId::Structural("wupgrade/stat/" + std::to_string(index)),
                [index, fallback]() {
                    const std::vector<WireRecord>& fresh
                        = FetchWeaponUpgradeWords(GameUI::ReadWeaponUpgrade(gScreen));
                    for (const WireRecord& live : fresh) {
                        if (RecField(live, "kind") != "stat"
                            || atoi(RecField(live, "index").c_str()) != index)
                            continue;
                        const std::string text
                            = JoinPhrases(RecField(live, "label"), RecField(live, "value"));
                        return text.empty() ? fallback : text;
                    }
                    return fallback;
                });
        }
        if (any)
            b.PopContext();
    }

    // ---- the customize rows: name, colour, pattern ----
    if (!view.customize.empty()) {
        b.BeginStop("customize");
        const std::string title = WeaponUpgradeHeaderLine(words, "customtitle");
        if (!title.empty())
            b.PushContext(title, "", /*positions*/ true);
        for (const GameUI::OptionRow& row : view.customize) {
            const int index = row.index;
            ControlId id
                = ControlId::Referenced(row.handle, "wupgrade/customize/" + std::to_string(index));
            gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [index]() {
                GameUI::SelectWeaponCustomizeRow(GameUI::ReadWeaponUpgrade(gScreen), index);
            }};
            NodeVtable vt;
            vt.Type = &ButtonType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(
                row.label.empty() ? Vocab::CommandFallback(index) : row.label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            // The pattern row's value is its current pattern's name; the colour row is a swatch
            // with no words at all, named by its hue (Vocab::ColourName — an aid) and silent
            // while the weapon wears the default, which the game draws as no swatch.
            const std::string value = row.widget == GameUI::OptionWidget::ColorChip
                ? Vocab::ColourName(row.value)
                : row.value;
            if (!value.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(value));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            if (row.disabled) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
                vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            }
            vt.OnActivate = [index]() {
                GameUI::ActivateWeaponCustomizeRow(GameUI::ReadWeaponUpgrade(gScreen), index);
            };
            vt.OnTooltip = PanelTooltipAction(row.handle);
            b.AddItem(std::move(id), std::move(vt));
        }
        if (!title.empty())
            b.PopContext();
    }

    AddResourceStop(b);
    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::string WeaponUpgradeName()
{
    const GameUI::WeaponUpgradeView view = GameUI::ReadWeaponUpgrade(gScreen);
    const std::vector<WireRecord>& words = FetchWeaponUpgradeWords(view);
    if (view.trait) {
        const WireRecord* trait = FindRecord(words, "trait");
        const std::string title = trait ? RecField(*trait, "title") : std::string();
        return title.empty() ? std::string(Vocab::ScreenWeaponPatternFallback) : title;
    }
    // The weapon, then whose — the two facts a player wants confirmed on arrival.
    std::string name = WeaponUpgradeHeaderLine(words, "weapon");
    AppendPhrase(name, WeaponUpgradeHeaderLine(words, "who"));
    return name.empty() ? std::string(Vocab::ScreenWeaponUpgradeFallback) : name;
}

// ---- soldier customization (the UICustomize family) — docs/customize-recon.md §2 ----
//
// One recipe for the whole family, because the family is one layout: a soldier header over a
// list of mecha rows, on the category menu, on every category screen, and on the option picker
// pushed over any of them. The rows retain their words (label, current choice, checkbox state,
// button label, a swatch's colour), so the companion supplies only the header line, the screen's
// localized title and the info screen's biography box.
//
// THREE STOPS in the screen's own order: the soldier (a spinner while the game offers the cycle,
// which vanilla puts on Tab and LeftShift — both the layer's, and only inside the armory), the
// rows under the screen's title (the picker's rows under the label of the row that opened it,
// since the picker keeps no title of its own), and on the info screen the biography. While the
// COLOUR SELECTOR is up the whole graph is its grid instead: one row per grid row, so Up/Down
// keep the column, each chip named by its hue (an aid — the game draws a swatch and a number).
//
// Enter is the screen's own; Escape stays the game's (the picker reverts, the selector reverts,
// the screen closes). The picker's PREVIEW button — the voice picker's, on every row — is the
// row's secondary action, so a voice can be heard without being chosen.

constexpr const char* kCustomizeReaderClass = "X2AccessCustomizeReader";

// Keyed on the rows, the screen and the UNIT pointer, discriminated on the unit id: the family
// REUSES its rows across UpdateData (GetListItem spawns only past ItemCount), so a soldier cycle
// changes neither the row set nor the screen — the unit is what changes, and a character-pool
// unit has no ObjectID to discriminate on, hence the pointer. A name or biography edit goes
// through the text-entry dialog, whose push detaches this recipe and drops the cache on the way.
WireCache gCustomizeWords(kCustomizeReaderClass, "DescribeCustomize");

const std::vector<WireRecord>& FetchCustomizeWords(const GameUI::CustomizeView& view)
{
    std::vector<void*> key;
    key.reserve(view.rows.size() + 2);
    for (const GameUI::OptionRow& row : view.rows)
        key.push_back(row.handle);
    key.push_back(view.unit);
    key.push_back(view.screen);
    return gCustomizeWords.Get(std::move(key), view.unitId);
}

std::string CustomizeHeaderField(const std::vector<WireRecord>& words, const char* key)
{
    const WireRecord* header = FindRecord(words, "header");
    return header ? RecField(*header, key) : std::string();
}

// The soldier stop every screen of the family opens with — the armory hub's shape: the header
// line, a spinner while the game offers the cycle, through the companion behind the screen's own
// gate (the rows are reused, so the verb helper's invalidation is what makes the re-read fresh).
void AddCustomizeSoldierStop(GraphBuilder& b, const std::vector<WireRecord>& words, bool canCycle)
{
    b.BeginStop("soldier");
    b.PushContext("", "", /*positions*/ false);
    std::string who = CustomizeHeaderField(words, "who");
    if (who.empty())
        who = Vocab::SoldierFallback;
    NodeVtable vt;
    vt.Type = canCycle ? &SpinnerType() : &TextType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(who));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    if (canCycle) {
        vt.OnAdjust = [](int sign, bool) {
            CallCompanionVerb(
                gCustomizeWords, kCustomizeReaderClass, "CycleCustomizeSoldier", sign > 0 ? 1 : -1);
        };
        vt.StateText = []() {
            return CustomizeHeaderField(FetchCustomizeWords(GameUI::ReadCustomize(gScreen)), "who");
        };
    }
    b.AddItem(ControlId::Structural("customize/soldier"), std::move(vt));
    b.PopContext();
}

// One row of a category screen as a node: the label, the current choice as a value (a swatch by
// its hue, a checkbox by its state), a greyed row's state with the reason the game parked in its
// tooltip. Every non-checkbox row opens something when pressed, which makes it a button.
NodeVtable CustomizeRowVtable(const GameUI::OptionRow& row)
{
    NodeVtable vt;
    vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;

    std::string valueText;
    switch (row.widget) {
    case GameUI::OptionWidget::Checkbox:
        vt.Type = &CheckboxType();
        valueText = row.checked ? Vocab::Checked : Vocab::Unchecked;
        break;
    case GameUI::OptionWidget::ColorChip:
        vt.Type = &ButtonType();
        valueText = Vocab::ColourName(row.value);
        break;
    default:
        vt.Type = &ButtonType();
        valueText = row.value;
        break;
    }
    if (!valueText.empty()) {
        // LIVE: a colour accepted or a class changed repaints the row under the cursor, and the
        // fresh render's closure answers the synchronous feedback path.
        vt.Announcements.emplace_back(NodeAnnouncement::Static(valueText));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        vt.Announcements.back().Live = true;
        vt.StateText = [valueText]() { return valueText; };
    }
    if (row.disabled) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
        vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        // SetDisabled(disabled, Reason) parks the why on the row's BG tooltip; read here so the
        // reason rides the row, as the armory hub's does, rather than waiting for Space.
        const std::string reason = GameUI::ReadRowTooltip(row.handle);
        if (!reason.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
            vt.Announcements.back().Kind = AnnouncementKinds::Reason;
        }
    }
    vt.OnTooltip = [handle = row.handle]() {
        std::string tip = GameUI::ReadRowTooltip(handle);
        if (!tip.empty())
            Narrator::Say(Narrator::Channel::Aid, tip);
    };
    return vt;
}

// One option of the picker: the option's name, the PREVIEW button's label where the row carries
// one, and `selected` on the choice the soldier wears now — where the game lands, and what
// Escape reverts to (the pattern picker's rule).
NodeVtable CustomizeOptionVtable(const GameUI::OptionRow& row, const GameUI::CustomizeView& view)
{
    NodeVtable vt;
    vt.Type = &ButtonType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    const std::string preview = view.voice ? view.previewLabel
        : row.widget == GameUI::OptionWidget::Button ? row.value : std::string{};
    if (!preview.empty()) {
        // Advertised as well as bound: an unadvertised verb is one nobody presses.
        vt.Announcements.emplace_back(
            NodeAnnouncement::Static(preview + ": "
                + (KeyboardGate::ControllerMode() ? std::string(Vocab::KeyBackspacePad)
                                                  : std::string(Vocab::KeyBackspace))));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
    }
    if (row.index == view.startingIndex) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Selected));
        vt.Announcements.back().Kind = AnnouncementKinds::Selected;
    }
    if (row.disabled) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
        vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
    }
    return vt;
}

std::unique_ptr<GraphRender> BuildColorSelector(const GameUI::CustomizeView& view)
{
    GraphBuilder b;
    b.BeginStop("colours");
    // The list is hidden under the grid but keeps its selection: the row that opened the grid
    // names it (HAIR COLOR, MAIN COLOR…), as it does for a sighted player who just pressed it.
    std::string title;
    for (const GameUI::OptionRow& row : view.rows) {
        if (row.index == view.selected) {
            title = row.label;
            break;
        }
    }
    if (title.empty())
        title = Vocab::CustomizeColours;
    b.PushContext(title, "", /*positions*/ false);

    ControlId start;
    int currentRow = -1;
    bool rowOpen = false;
    for (const GameUI::ColorChip& chip : view.chips) {
        if (chip.row != currentRow) {
            if (rowOpen)
                b.EndRow();
            // One key for every grid row: column-preserving Up/Down across the whole grid.
            b.StartRow("chips");
            currentRow = chip.row;
            rowOpen = true;
        }
        const int index = chip.index;
        ControlId id = ControlId::Referenced(chip.handle, "customize/chip/" + std::to_string(index));
        gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false,
            [index]() { GameUI::SelectColorChip(GameUI::ReadCustomize(gScreen), index); }};

        NodeVtable vt;
        vt.Type = &ButtonType();
        std::string name = Vocab::ColourName(chip.hex);
        if (name.empty())
            name = Vocab::ColourUnknown;
        vt.Announcements.emplace_back(NodeAnnouncement::Static(std::move(name)));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // The number the chip draws in its corner — the game's own identity for it.
        vt.Announcements.emplace_back(NodeAnnouncement::Static(std::to_string(index)));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        if (index == view.initialColor) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Selected));
            vt.Announcements.back().Kind = AnnouncementKinds::Selected;
        }
        vt.OnActivate
            = [index]() { GameUI::ActivateColorChip(GameUI::ReadCustomize(gScreen), index); };

        // Land where the game's navigator is (the chip it highlighted on opening is the colour
        // worn now), else on that colour.
        if (chip.focused || (!start.IsValid() && index == view.initialColor))
            start = id;
        b.AddItem(std::move(id), std::move(vt));
    }
    if (rowOpen)
        b.EndRow();
    b.PopContext();
    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::unique_ptr<GraphRender> BuildCustomize()
{
    const GameUI::CustomizeView view = GameUI::ReadCustomize(gScreen);
    if (view.colorSelector)
        return BuildColorSelector(view);

    const std::vector<WireRecord>& words = FetchCustomizeWords(view);
    const bool canCycle = CustomizeHeaderField(words, "cycle") == "1";

    GraphBuilder b;
    AddCustomizeSoldierStop(b, words, canCycle);

    // ---- the rows ----
    b.BeginStop("options");
    std::string title = view.trait ? view.openerLabel : CustomizeHeaderField(words, "title");
    if (title.empty())
        title = view.trait ? std::string(Vocab::ScreenCustomizeOptionsFallback) : std::string(Vocab::ScreenCustomizeFallback);
    b.PushContext(title, "", /*positions*/ true);
    ControlId start;
    bool haveStart = false;
    for (const GameUI::OptionRow& row : view.rows) {
        const int index = row.index;
        ControlId id = ControlId::Referenced(row.handle, "customize/row/" + std::to_string(index));
        gFocus[id.StructuralKey] = FocusTarget{index, nullptr, false};

        NodeVtable vt = view.trait ? CustomizeOptionVtable(row, view) : CustomizeRowVtable(row);
        // Offered even when greyed: the row's own Click refuses a disabled row silently, where
        // a missing node would refuse it with nothing either — and a checkbox row's box is
        // toggled through the screen, which is the one path its read-only box answers.
        vt.OnActivate
            = [index]() { GameUI::ActivateCustomizeRow(GameUI::ReadCustomize(gScreen), index); };
        if (view.trait && (view.voice || row.widget == GameUI::OptionWidget::Button)) {
            // PREVIEW is a row button or the voice screen's X command. Enter picks and closes;
            // the secondary action previews the selected voice while keeping the picker open.
            vt.OnSecondary
                = [index]() { GameUI::PressCustomizeRow(GameUI::ReadCustomize(gScreen), index); };
        }

        // Land on the game's own selection — on the picker that is the choice worn now.
        if (!haveStart && (index == view.selected || !start.IsValid())) {
            start = id;
            haveStart = index == view.selected;
        }
        b.AddItem(std::move(id), std::move(vt));
    }
    b.PopContext();

    // ---- the biography box, on the info screen ----
    if (const WireRecord* bio = FindRecord(words, "bio")) {
        b.BeginStop("biography");
        // Label and text as one line: the box is a caption over a paragraph, and an empty
        // paragraph still leaves the caption — which is what the screen draws.
        const std::string line = JoinPhrases(RecField(*bio, "label"), RecField(*bio, "text"));
        if (!line.empty())
            b.AddLabel(ControlId::Structural("customize/bio"), [line]() { return line; });
    }

    AddResourceStop(b);
    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::string CustomizeName()
{
    const GameUI::CustomizeView view = GameUI::ReadCustomize(gScreen);
    if (view.trait) {
        // The picker keeps no title: the row that opened it is what a sighted player just read.
        return view.openerLabel.empty() ? std::string(Vocab::ScreenCustomizeOptionsFallback)
                                        : view.openerLabel;
    }
    const std::vector<WireRecord>& words = FetchCustomizeWords(view);
    std::string name = CustomizeHeaderField(words, "title");
    if (name.empty())
        name = Vocab::ScreenCustomizeFallback;
    // Then whose — the fact a soldier cycle two screens up makes worth confirming.
    AppendPhrase(name, CustomizeHeaderField(words, "who"));
    return name;
}

bool SetCustomizeListIndex(void* screen, int index)
{
    return GameUI::SetCustomizeSelection(GameUI::ReadCustomize(screen), index);
}

// ---- manage equipment (UIManageEquipmentMenu) — docs/customize-recon.md §1 ----
//
// The pause menu's shape over three rows: strip items, strip gear, strip weapons. Each Enter
// raises the game's own confirmation (the dialog recipe) and closes this menu behind it. On
// mouse+keyboard the menu itself is reached only through a nav-help button, which the loadout
// and squad-select recipes expose as their own verbs.
std::unique_ptr<GraphRender> BuildManageEquipment()
{
    const GameUI::ManageEquipmentView view = GameUI::ReadManageEquipment(gScreen);
    if (view.options.empty())
        return nullptr; // OnInit has not built the rows yet

    GraphBuilder b;
    b.BeginStop("options");
    for (const GameUI::MenuItem& opt : view.options) {
        const int index = opt.index;
        ControlId id = ControlId::Referenced(opt.handle, "manage/" + std::to_string(index));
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
        vt.OnActivate = [index]() {
            GameUI::ActivateManageEquipmentRow(GameUI::ReadManageEquipment(gScreen), index);
        };
        vt.OnTooltip = ListItemTooltipAction(opt.handle);
        b.AddItem(std::move(id), std::move(vt));
    }
    return b.Build();
}

std::string ManageEquipmentName()
{
    const std::string title = GameUI::ReadManageEquipment(gScreen).title;
    return title.empty() ? std::string(Vocab::ScreenManageEquipmentFallback()) : title;
}

bool SetManageEquipmentListIndex(void* screen, int index)
{
    return GameUI::SetManageEquipmentSelection(GameUI::ReadManageEquipment(screen), index);
}

// ---- the geoscape's mission tray (UIStrategyMap) ----
//
// The globe itself is unreachable from the keyboard — pin selection is per-frame and
// ISCONTROLLERACTIVE-gated, so it is not the ant farm's one-call ungate — but the TRAY along the
// bottom is the game's own list of everything actionable, and its navigator already answers the
// arrows on mouse+keyboard. What the mouse-active guard withholds is only the visible half:
// UIStrategyMap_MissionIcon.OnReceiveFocus early-returns, so there are no selection brackets, no
// camera fly-to and no tooltip refresh. This recipe supplies those three and the voice.
//
// Claiming the arrows is deliberate and costs the player nothing they cannot get back: bare
// arrows pan the globe, Ctrl+arrow still does (the leniency rule), and panning actively degrades
// our own data — an off-screen pin stops updating (UpdateVisuals gates on bOnScreen), so sharing
// the axis would leave the reader describing widgets holding class defaults.

// The icon our hover currently sits on, so the next move can hand the one being LEFT its
// matching MOUSE_OUT. The pair is symmetric by design — IN saves the camera location and sets
// bOverrideZoomHide, OUT restores and clears both — so an unmatched IN strands the pin in its
// hover state and overwrites the saved location with a site the player never asked to return to.
//
// Stored as a raw pointer and always re-matched against a freshly read view before use: the
// twenty icons are spawned once and reused, so the pointers are stable across UpdateMissions,
// but a screen teardown collects them and a stale one must never be called into.
void* gGeoHovered = nullptr;

// eSMS_Flight — the Avenger is in transit and the game itself takes NO input on this screen:
// UIStrategyMap.OnUnrealCommand opens with `if(m_eUIstate == eSMS_Flight) return true;`, above
// even its release check. Attaching there would claim the arrows for a tray whose icons cannot
// be acted on and whose pins are moving under the camera, so the layer stands down for exactly
// as long as the game does. It is also the state the pins are least readable in — UpdateVisuals
// skips UpdateFromGeoscapeEntity entirely while bFlightMode.
constexpr int kStrategyMapFlight = 2;

void* ProbeGeoscape()
{
    void* screen = GameUI::FindStrategyMapScreen();
    if (!screen || !GameUI::IsScreenFocused(screen))
        return nullptr;
    if (GameUI::ReadStrategyMap(screen).uiState == kStrategyMapFlight)
        return nullptr;
    return screen;
}

std::string GeoscapeName()
{
    return Vocab::ScreenGeoscapeFallback();
}

// ---- stop 2: the region pins' two buttons (docs/surfaces/strategy.md, "Region actions") ----
//
// MAKE CONTACT and the captionless radio-tower button, which between them are the whole
// resistance economy and which vanilla wires to no key at all — see X2AccessGeoScanner's own
// header for the four dead ends that leave them mouse-and-controller-only.
//
// ⛔ This is PARITY, not an aid, and that is the whole reason it is a Tab stop next to the tray
// while the world ring stays on PageUp/PageDown. Both buttons are DRAWN, on screen, right now, on
// a pin a sighted player can click. The ring enumerates seventeen regions nobody can read off the
// globe; this enumerates the two or three the globe is currently offering a verb on.
constexpr const char* kGeoScannerClass = "X2AccessGeoScanner";

// Verb codes, matching X2AccessGeoScanner's VERB_CONTACT / VERB_RELAY.
constexpr int kGeoVerbContact = 0;
constexpr int kGeoVerbRelay = 1;

// ⛔ CACHED ON THE SCREEN, which needs an argument because this payload is game STATE and not
// widgets — a pointer key cannot see a region change resistance level. It works because every
// transition that changes this set pops a MODAL: contact completing (eAlert_ContactMade), a relay
// completing (eAlert_OutpostBuilt), a region unlocking (UnlockPopup), the ResistanceRadio tech
// finishing, and our own verb (which opens the confirm alert). A modal pushes a screen, the
// navigator detaches, and Detach() calls InvalidateWireCaches() — so the set is re-asked exactly
// when it can have moved. The tray handles ride along in the key as a free second signal.
//
// ⚠ The one case neither covers is a console command; not worth a per-render outbound call.
WireCache gGeoActions(kGeoScannerClass, "DescribeRegionActions");

// What KIND of pin a tray entry is and the state its pin draws, from the companion
// (X2AccessGeoScanner.DescribeEntryLead): "Scan site, Avenger here, scanning", "Mission",
// "MISSION LOCKED!". Asked at ANNOUNCE time with the pin's own ObjectID, because the Avenger
// landing or a scan starting changes it while the player is parked on the entry. Empty when the
// companion cannot answer, which leaves the title alone as it was before.
std::string GeoEntryLead(int entityId)
{
    if (entityId == 0)
        return std::string();
    struct {
        int32_t ObjectID;
    } params{entityId};
    std::string result;
    if (!GameUI::CallCompanion(kGeoScannerClass, "DescribeEntryLead", &params, &result))
        return std::string();
    return GameUI::CleanText(result);
}

// Fire one of the two verbs. The companion re-checks the gate by (region, verb) before acting —
// the geoscape clock keeps running under this stop, so the region can have changed level between
// the render that spoke a line and the Enter that acts on it.
void CallGeoAction(int regionId, int verb)
{
    struct {
        int32_t RegionID;
        int32_t Verb;
    } params{regionId, verb};
    if (!GameUI::CallCompanion(kGeoScannerClass, "ActivateRegionAction", &params, nullptr))
        return;
    // The alert this opens detaches us and invalidates every cache on the way out; do it here
    // too, for the path where the verb was refused and no alert appeared.
    gGeoActions.Invalidate();
}

// The scan node: the pad's way to start the clock. A key reaches ToggleScan as Space (or Enter, ours
// here), and a pad press is a synthetic key that runs mod claims only, so without this node a pad
// player has no route to a scan and time can never pass. It is a node rather than a mapped button
// because the layer's own buttons are already spoken for (Y is Space, a key the tray does not
// claim) and a node needs no new gate: the same list the Dark Events verb is on, available in both
// modes, spoken by name.
//
// The label is the game's own nav-help verb (m_strScanSite, or m_strStopTime while the clock is
// running), read at announce time because the clock changes it under the player. Activation is
// GeoScanner::ToggleScan: the game's own gate (scanning allowed at the Avenger's location) and,
// when it refuses, the game's own reason (m_strScanDisabled); otherwise the screen's own ToggleScan.
void AddScanNode(GraphBuilder& b)
{
    NodeVtable vt;
    vt.Type = &ButtonType();
    vt.Announcements.emplace_back(
        []() {
            const GameUI::GeoClock clock = GameUI::ReadGeoClock(gScreen);
            return clock.valid && clock.scanning ? Vocab::GeoscapeStopTimeVerb()
                                                 : Vocab::GeoscapeScanVerb();
        },
        /*live*/ false, AnnouncementKinds::Label);
    vt.OnActivate = []() { GeoScanner::ToggleScan(); };
    b.AddItem(ControlId::Structural("geoscape/scan"), std::move(vt));
}

void BuildRegionActions(GraphBuilder& b, const GameUI::StrategyMapView& view)
{
    // The stop always exists now: the scan node is in it, ahead of the region buttons.
    b.BeginStop("actions");
    AddScanNode(b);

    std::vector<void*> key;
    key.reserve(view.icons.size() + 1);
    for (const GameUI::TrayIcon& icon : view.icons)
        key.push_back(icon.handle);
    key.push_back(view.screen);

    bool any = false;
    for (const WireRecord& rec : gGeoActions.Get(std::move(key))) {
        if (RecField(rec, "kind") != "action")
            continue;
        const std::string region = RecField(rec, "region");
        const int regionId = atoi(RecField(rec, "id").c_str());
        // ⛔ An unnamed or unidentified record is DROPPED rather than given an anonymous stop —
        // and this is the one place that is safe to do here, because these fields are keyed and
        // never positional (CLAUDE.md's empty-field rule). A node reading "button, 2 of 3" with
        // no region would offer to spend supplies somewhere the player cannot name.
        if (region.empty() || regionId == 0)
            continue;
        const int verb = RecField(rec, "verb") == "relay" ? kGeoVerbRelay : kGeoVerbContact;

        if (!any) {
            // Its own stop, and a context label because the buttons have no group name of their
            // own: on screen their grouping is spatial (each sits on its region's pin), which is
            // exactly the channel this layer cannot use.
            b.PushContext(Vocab::GeoscapeRegionActions);
            any = true;
        }

        // Keyed by ObjectID, stable over the whole campaign — there is no widget here to key on,
        // and the verb is part of the identity because a region can offer a different one after
        // the state moves.
        ControlId id = ControlId::Structural(
            "geoscape/action/" + std::to_string(verb) + "/" + std::to_string(regionId));

        NodeVtable vt;
        vt.Type = &ButtonType();

        // Region first, verb second: the region is what tells the entries apart, and on a stop
        // where every line is one of two verbs the place is the news.
        vt.Announcements.emplace_back(NodeAnnouncement::Static(region));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;

        auto value = [&vt](std::string text) {
            if (text.empty())
                return;
            vt.Announcements.emplace_back(NodeAnnouncement::Static(std::move(text)));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        };

        value(RecField(rec, "label"));
        // The "+N supplies" figure the pin draws beside the button as HoverInfo — the whole
        // reason for the verb, and the number a sighted player compares regions on.
        value(RecField(rec, "income"));
        // Cost and time as the alert labels them ("Cost", "Time"), joined here rather than in the
        // companion so a label the game left empty leaves no separator behind.
        value(JoinPhrases(RecField(rec, "costlabel"), RecField(rec, "cost")));
        value(JoinPhrases(RecField(rec, "timelabel"), RecField(rec, "time")));
        // Both refusals are still ACTIVATABLE, exactly as the pin's button is: the game shows the
        // button whatever you can afford and explains itself inside the alert. Saying so here
        // just means the player learns it before spending a keypress.
        if (RecField(rec, "afford") == "0")
            value(Vocab::GeoscapeCannotAfford);
        if (RecField(rec, "comms") == "0")
            value(Vocab::GeoscapeNoComms);

        vt.OnActivate = [regionId, verb]() { CallGeoAction(regionId, verb); };

        b.AddItem(std::move(id), std::move(vt));
    }

    if (any)
        b.PopContext();
}

// ---- stop 3: the Avatar Project meter (docs/surfaces/strategy.md, "Avatar project meter") ----
//
// PARITY: the meter is drawn top centre of the geoscape from the moment doom first rises, and the
// countdown that replaces it when the project completes is the loudest thing on the screen. It is
// a read-only stop like the resource strip, not a control — UIStrategyMap_HUD spawns no widget
// under the pips and nothing about the meter is clickable.
//
// The words: the panel's own title and countdown label, the pip count the panel retains
// (CachedDoom), the maximum and the timer values from the companion (neither is retained — the
// maximum is the loop bound of the Flash push, the timer goes out as nine strings). "N out of M" is
// the same Vocab::Fraction the monthly report reads this meter with, so the two cannot drift.
// Countdown values are read at ANNOUNCE time: the clock keeps running under this stop.
//
// ⛔ The change on this meter is NOT announced from here — a doom sequence runs in flight mode,
// where this recipe stands down. doom_meter.cpp watches it from outside and shares the wording.
WireCache gGeoDoom(kGeoScannerClass, "DescribeDoom");

void BuildDoomStop(GraphBuilder& b, void* screen)
{
    GameUI::DoomMeterView meter = GameUI::ReadDoomMeter(screen);
    if (!meter.hud)
        return;

    // Keyed on the HUD and the screen: the maximum is fixed for a campaign, and the shown flag
    // can only turn on during a doom sequence — which runs in flight mode, which detaches this
    // recipe, which invalidates every wire cache. CachedDoom and the countdown flag are read
    // natively below, so a re-attach after the sequence sees the new state either way.
    const std::vector<WireRecord>& recs = gGeoDoom.Get({meter.hud, screen});
    const WireRecord* rec = FindRecord(recs, "doom");

    // UpdateData's own three-way gate: the countdown, or the pips once doom has ever been above
    // zero (bHasSeenDoomMeter — the companion's half), or nothing. The native half covers the
    // frames before the companion answers.
    const bool shown = meter.countdown || meter.cachedDoom > 0
        || (rec && RecField(*rec, "shown") == "1");
    if (!shown)
        return;
    const int max = rec ? atoi(RecField(*rec, "max").c_str()) : 0;

    b.BeginStop("avatar");

    NodeVtable vt;
    vt.Type = &TextType();

    // Title or countdown label, whichever the panel is drawing — decided live, because the
    // countdown can appear while the player is parked on this stop.
    vt.Announcements.emplace_back(
        []() {
            GameUI::DoomMeterView live = GameUI::ReadDoomMeter(gScreen);
            if (live.countdown && !live.counterLabel.empty())
                return live.counterLabel;
            return live.title.empty() ? std::string(Vocab::DoomTitleFallback()) : live.title;
        },
        /*live*/ false, AnnouncementKinds::Label);

    vt.Announcements.emplace_back(
        [max]() {
            GameUI::DoomMeterView live = GameUI::ReadDoomMeter(gScreen);
            if (live.countdown) {
                // CountdownLine carries the label itself so the change watch can speak it as
                // one line; here the label is the Label part above, so take the values only.
                std::string line = DoomMeter::CountdownLine(live);
                if (!line.empty() && !live.counterLabel.empty()
                    && line.compare(0, live.counterLabel.size(), live.counterLabel) == 0) {
                    line.erase(0, live.counterLabel.size());
                    while (!line.empty() && line.front() == ' ')
                        line.erase(0, 1);
                }
                return line;
            }
            return max > 0 ? Vocab::Fraction(live.cachedDoom, max)
                           : std::to_string(live.cachedDoom);
        },
        /*live*/ false, AnnouncementKinds::Value);

    // ⛔ No OnActivate and no focus write-back: there is nothing under the pips to press, and
    // the screen's navigator never held the HUD.
    b.AddItem(ControlId::Structural("geoscape/avatar"), std::move(vt));
}

std::unique_ptr<GraphRender> BuildGeoscape()
{
    GameUI::StrategyMapView view = GameUI::ReadStrategyMap(gScreen);

    GraphBuilder b;
    b.BeginStop("tray");

    if (view.icons.empty()) {
        // Legitimate, not a fault: with no missions live, no scan site available and no faction
        // met, UpdateMissions binds nothing and hides all twenty slots. Naming the way out
        // matters most here, as it does in an empty room — with no nodes to move between, a
        // player has nothing to feel their way with.
        b.AddLabel(ControlId::Structural("geoscape/empty"), []() {
            return std::string(Vocab::GeoscapeTrayEmpty) + ". " + GeoscapeLeaveHintText();
        });
        // Time must still be able to pass from an empty tray.
        b.BeginStop("actions");
        AddScanNode(b);
        BuildDoomStop(b, gScreen);
        AddResourceStop(b);
        return b.Build();
    }

    // A horizontal row, because that is what the tray IS on screen — Left/Right step it, which
    // is also the direction the game's own navigator moves in (HorizontalNavigation is set in
    // InitScreen).
    b.StartRow("tray");

    for (const GameUI::TrayIcon& icon : view.icons) {
        // Keyed by the pin's ObjectID where there is one: the tray is rebuilt whenever the map
        // changes and a slot index is not stable across that, while an ObjectID is stable over
        // the whole campaign history. Placeholders have no entity, so they key by slot.
        ControlId id = ControlId::Referenced(icon.handle,
            "geoscape/" + std::string(icon.entityId ? "e" : "s")
                + std::to_string(icon.entityId ? icon.entityId : icon.slot));

        NodeVtable vt;
        vt.Type = &ButtonType();

        if (icon.placeholder) {
            // The slot of a faction not yet met. The game gives it no tooltip at all, so a
            // sighted player hovering it learns nothing either — the grey Faction_unknown art is
            // the whole message. Parity is therefore "one of the faction slots, and you have not
            // met them", which is exactly what the PIN's generic localized noun plus our clause
            // says. ⛔ Never name WHICH faction: the icon deliberately does not, and the tray
            // slot order (Reaper, Skirmisher, Templar) would leak it.
            const std::string label
                = icon.pinHeader.empty() ? std::string(Vocab::GeoscapeUnmetFaction)
                                         : icon.pinHeader;
            vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            if (!icon.pinHeader.empty()) {
                vt.Announcements.emplace_back(
                    NodeAnnouncement::Static(Vocab::GeoscapeUnmetFaction));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            // Y re-reads what the stop says: the game draws no tooltip for this slot, so the row
            // IS everything on screen, and a key answered with silence would read as broken.
            vt.OnTooltip = [label, unmet = !icon.pinHeader.empty()]() {
                std::string line = label;
                if (unmet)
                    AppendPhrase(line, std::string(Vocab::GeoscapeUnmetFaction));
                Narrator::Say(Narrator::Channel::Aid, line);
            };
        } else {
            // The game's own hover tooltip, verbatim: Title is the site, Body the detail
            // ("НЕПОВРЕЖДЕННЫЕ СТРОЕНИЯ: АФРИКА" / "Новобранцы: 6 дн. осталось"). Read at
            // ANNOUNCE time rather than closed over, because our own MOUSE_IN refreshes them —
            // it re-fetches the scan site from the history first, so a days-remaining count
            // that has ticked since UpdateMissions last ran is current by the time we speak.
            void* handle = icon.handle;
            // Never silence. A tooltip is spawned lazily by SetMissionIconTooltip, so an icon
            // bound this frame can legitimately have none yet — and a stop that says only
            // "button, 3 of 5" tells a player nothing at all. The pin's own generic localized
            // noun ("RESISTANCE HQ", "POINT OF INTEREST") is the honest last word for that.
            const std::string titleFallback = icon.title.empty() ? icon.pinHeader : icon.title;
            // The label LEADS with the kind (scan site or mission) and, for a scan site, whether the
            // Avenger is parked there and scanning; a locked pin leads with the game's locked word.
            // A scan site named "CONVOY AMBUSH" once read exactly like a mission of that name.
            const int entityId = icon.entityId;
            vt.Announcements.emplace_back(
                [handle, titleFallback, entityId]() {
                    GameUI::StrategyMapView live = GameUI::ReadStrategyMap(gScreen);
                    std::string title = titleFallback;
                    for (const GameUI::TrayIcon& t : live.icons)
                        if (t.handle == handle) {
                            if (!t.title.empty())
                                title = t.title;
                            break;
                        }
                    return JoinPhrases(GeoEntryLead(entityId), title);
                },
                /*live*/ false, AnnouncementKinds::Label);

            const std::string bodyFallback = icon.body;
            if (!bodyFallback.empty()) {
                vt.Announcements.emplace_back(
                    [handle, bodyFallback]() {
                        GameUI::StrategyMapView live = GameUI::ReadStrategyMap(gScreen);
                        for (const GameUI::TrayIcon& t : live.icons)
                            if (t.handle == handle)
                                return t.body.empty() ? bodyFallback : t.body;
                        return bodyFallback;
                    },
                    /*live*/ false, AnnouncementKinds::Value);
            }

            // Send the Avenger there — or make contact, or build the outpost, or start the
            // scan, whichever the game's own priority picks for this pin. Vanilla reaches none
            // of it from the keyboard: FXS_BUTTON_A is the only entry, so this is the layer
            // supplying a route the game already built and never wired to a key.
            //
            // ⚠ It acts on the game's SelectedMapItem, which our focus write-back has already
            // moved onto this icon — so the icon is re-read live and handed over so the call can
            // CHECK that, not so it can send to it. When the two disagree the Avenger flies
            // somewhere the player never chose, which is the failure that has to be impossible.
            //
            // The pin the Avenger is parked at is the exception, and the game's own: its A
            // (UIStrategyMap_MissionIcon.OnUnrealCommand) calls StrategyMap2D.ToggleScan when the
            // Avenger is at that site and it can be scanned, and clicks otherwise. The click on
            // the parked site does nothing, which is how pad A here was silent while Space
            // scanned. The same call the icon makes, with no gate of ours in front of it: the
            // companion has already applied the icon's own condition.
            vt.OnActivate = [handle = icon.handle, entityId]() {
                if (entityId != 0) {
                    struct {
                        int32_t ObjectID;
                    } params{entityId};
                    std::string press;
                    if (GameUI::CallCompanion(kGeoScannerClass, "DescribeTrayPress", &params, &press)
                        && press.find("kind=scan") != std::string::npos) {
                        GameUI::ToggleGeoScan(gScreen);
                        return;
                    }
                }
                GameUI::StrategyMapView live = GameUI::ReadStrategyMap(gScreen);
                for (const GameUI::TrayIcon& t : live.icons)
                    if (t.handle == handle) {
                        GameUI::ActivateTraySelection(live, t);
                        return;
                    }
            };

            // Y (the pad's details key): the tooltip the map DRAWS beside the pin, a different
            // text from the row's own words ("Scanning at this site provides a steady increase in
            // Intel."). The companion reads it from the tooltip manager's data row the screen
            // itself activates. Only when the pin owns none (a mission pin draws its words on the
            // tray icon) does Y fall back to re-reading the row, so the key is never silent.
            vt.OnTooltip = [handle, titleFallback, bodyFallback = icon.body, entityId]() {
                if (entityId != 0) {
                    struct {
                        int32_t ObjectID;
                    } params{entityId};
                    std::string tip;
                    if (GameUI::CallCompanion(kGeoScannerClass, "DescribePinTooltip", &params, &tip)) {
                        tip = GameUI::CleanText(tip);
                        if (!tip.empty()) {
                            Narrator::Say(Narrator::Channel::Aid, tip);
                            return;
                        }
                    }
                }
                GameUI::StrategyMapView live = GameUI::ReadStrategyMap(gScreen);
                std::string title = titleFallback;
                std::string body = bodyFallback;
                for (const GameUI::TrayIcon& t : live.icons)
                    if (t.handle == handle) {
                        if (!t.title.empty())
                            title = t.title;
                        if (!t.body.empty())
                            body = t.body;
                        break;
                    }
                std::string line = JoinPhrases(GeoEntryLead(entityId), title);
                AppendPhrase(line, body);
                if (!line.empty())
                    Narrator::Say(Narrator::Channel::Aid, line);
            };
        }

        // Focus write-back, two INDEPENDENT halves. Conflating them was the first version's bug.
        //
        //  1. Move the game's own navigator AND its SelectedMapItem, so both follow what was just
        //     spoken. Those are two calls, not one — UINavigator.SetSelected fires no delegate;
        //     see SetTraySelection, which owns the pair. This applies to placeholders TOO —
        //     measured live, an unmet faction's slot IS in NavigableControls — and
        //     SetTraySelection no-ops on the navIndex < 0 case by itself.
        //  2. Hand the icon the mouse hover, for the camera fly-to and the tooltip refresh. NOT
        //     for a placeholder: OnMouseEvent early-returns on an unmet faction before reaching
        //     any of that, so the game would not move the camera either, and pretending to would
        //     be worse than parity rather than better.
        void* handle = icon.handle;
        gFocus[id.StructuralKey] = FocusTarget{-1, nullptr, false, [handle]() {
            GameUI::StrategyMapView live = GameUI::ReadStrategyMap(gScreen);
            for (const GameUI::TrayIcon& t : live.icons) {
                if (t.handle != handle)
                    continue;
                GameUI::SetTraySelection(live, t);
                if (t.placeholder) {
                    ClearGeoscapeHover();
                    return;
                }
                if (gGeoHovered != handle)
                    ClearGeoscapeHover();
                if (GameUI::MoveTrayHover(t, /*entering*/ true))
                    gGeoHovered = handle;
                return;
            }
        }};

        b.AddItem(std::move(id), std::move(vt));
    }

    b.EndRow();

    // ---- stop 2: the two buttons on the region pins ----
    //
    // After the tray and before the HUD, which is both the screen's own order (the globe sits
    // between them) and the useful one: the tray stays the landing stop, so nothing a player
    // already knows moves. Silent when the globe is offering neither verb — an empty stop in the
    // Tab cycle is a place to get stuck.
    BuildRegionActions(b, view);

    // ---- stop 3: the Avatar Project meter ----
    //
    // Above the Dark Events button on screen, so before the HUD stop that holds it.
    BuildDoomStop(b, gScreen);

    // ---- stop 4: the HUD's four keyboard-unreachable verbs ----
    //
    // PARITY, which is what earns them a stop at all: Dark Events, Chosen Info and Resistance
    // Orders are drawn on screen and clickable with a mouse, and vanilla reaches none of them
    // from the keyboard (AddDarkEventsButton ends in DisableNavigation() on both the container
    // and the button; the two HUD buttons are children of StrategyMapHUD, which UpdateMissions'
    // Navigator.Clear() leaves out of the screen's navigator entirely). The ResNet toggle is a
    // nav-help hotlink with a controller-only key. So this is the ant-farm shape again — the
    // game has the verb and only the mouse can reach it.
    //
    // ⛔ And it is half of what justifies TAKING Tab on this screen (the region actions above are
    // the other half). The world ring and the ';' status block are AIDS — they enumerate regions
    // and continents no sighted player can read off the globe — so by the stop-list parity rule
    // they stay on their own keys and out of the Tab cycle. Everything IN the cycle is a control
    // the game has drawn and left unreachable, which is the test a stop has to pass.
    if (!view.verbs.empty()) {
        b.BeginStop("hud");
        for (const GameUI::HudVerb& verb : view.verbs) {
            const auto kind = verb.kind;
            ControlId id = ControlId::Structural(
                "geoscape/verb/" + std::to_string(static_cast<int>(kind)));

            NodeVtable vt;
            vt.Type = &ButtonType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(verb.label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;

            // The map-mode toggle is the one verb that HAS a state, and a sighted player reads
            // it off the globe itself changing — so speech has to say it outright.
            if (kind == GameUI::HudVerb::Kind::ResNetToggle) {
                const bool on = verb.on;
                vt.Announcements.emplace_back(NodeAnnouncement::Static(
                    on ? Vocab::GeoscapeResNetOn : Vocab::GeoscapeResNetOff));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }

            // Re-read at activation rather than closing over the verb: the handler runs from the
            // input drain a frame or more after this render, and the two HUD buttons are
            // Show()/Hide()n on every RefreshData — so the pointer captured here may describe a
            // verb the game has since taken off screen.
            vt.OnActivate = [kind]() {
                GameUI::StrategyMapView live = GameUI::ReadStrategyMap(gScreen);
                for (const GameUI::HudVerb& v : live.verbs) {
                    if (v.kind == kind) {
                        GameUI::ActivateHudVerb(live, v);
                        return;
                    }
                }
            };

            b.AddItem(std::move(id), std::move(vt));
        }
    }

    AddResourceStop(b);
    return b.Build();
}

// ---- the popup recipe (docs/popup-inventory.md §1-3) ----
//
// One recipe for every modal notification in the game: the strategy alert family (UIAlert, 118
// variants), the bespoke one-screen popups (faction, bond, ability, Chosen fragment/level-up/
// reveal, UFO attack), and the blocking progress dialog. They look nothing alike and they share
// exactly what a reader needs: the popup is the topmost stack screen, and its own
// OnUnrealCommand answers Enter and Escape at SCREEN level.
//
// TWO STOPS. The MESSAGE, one node per line — which is the point of this whole recipe: a bond
// alert or a Chosen reveal is several paragraphs, and speech is serial, so a player has to be
// able to step through it with Tab rather than sit through all of it to reach the part they
// wanted. Then the BUTTONS. Nothing goes in gFocus: every one of these screens either disables
// navigation on its buttons or spawns them with an empty label, so pushing the game's own focus
// at them would ask the navigator for something it refuses to keep.
//
// ⛔ Activation is the SCREEN's own OnUnrealCommand, never a button's Click. UIAlert's Button1/
// Button2 are spawned with InitButton(…, "", …) and get their labels only through Flash, so
// there is no delegate to reach that the screen's own accept path does not already run — and for
// several alert names OnUnrealCommand branches BEFORE dispatching (eAlert_Contact refuses when
// the player cannot afford contact, eAlert_TrainingComplete routes Enter to cancel rather than
// confirm). Sending the key keeps every one of those branches; poking a delegate loses them all.

constexpr const char* kPopupReaderClass = "X2AccessPopupReader";

// `text` unless it is only the card's title again (ignoring ASCII case and edge space, colon and
// full stop), in which case "". A localized repeat is byte-identical to the title, so no wider
// fold is needed.
std::string SansTitle(const std::string& text, const std::string& title)
{
    auto norm = [](const std::string& in) {
        size_t lo = 0, hi = in.size();
        while (lo < hi && (in[lo] == ' ' || in[lo] == '\t'))
            lo++;
        while (hi > lo
            && (in[hi - 1] == ' ' || in[hi - 1] == '\t' || in[hi - 1] == ':' || in[hi - 1] == '.'))
            hi--;
        std::string out = in.substr(lo, hi - lo);
        for (char& c : out)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        return out;
    };
    if (title.empty() || norm(text) != norm(title))
        return text;
    return std::string();
}

// ---- the dark events board (UIAdventOperations), a branch of the popup recipe ----
//
// The page the player opens each month. It is not a modal with a message, so the popup recipe's
// message-and-buttons shape does not fit; it is still the popup recipe's screen (one reader per
// surface), so the branch lives here and BuildPopup hands over on the class name.
//
// LAYOUT, in the screen's own order: a heading stop (the title, the help line, then the two
// countdowns when the screen draws them), ONE STOP PER CARD (title, then status, summary and
// quote for an open card; ONE line of concealed title, cost and unlock caption plus the reveal
// verb for a hidden one, so a landing speaks the price), then the
// actions stop. No column headings are drawn, so this is cards, not a sheet.
//
// ⛔ A HIDDEN card reads only what UpdateDarkEventCardLocked is handed: the concealed title the
// game's own getter answers, the cost and the unlock caption. The companion never asks the
// template for its real words, so nothing here can leak them.
//
// THE TWO INPUT MODES take different branches in the screen and one graph serves both, because
// every action below goes through the screen's OWN input handler or the handler a click ends in,
// never through a widget only one mode has:
//  - Mouse and keyboard: Back and the flip button are NavHelp buttons reachable only by mouse,
//    and Escape has no branch in the screen, so a keyboard player has no key at all. The recipe
//    sends the controller commands (B, Y) the screen handles in either mode.
//  - Controller: B closes, Y flips (only while an active event exists), X reveals the FIRST
//    affordable hidden card, and in the resistance report A or Enter continues. Per-card
//    reveal calls the click's handler with that card's index — the mouse path — so a player
//    standing on a card reveals THAT card, never another.
// No selection exists on this screen (the cards are not focusable), so there is nothing to set
// before an action; OnRevealClicked takes the index itself.
std::unique_ptr<GraphRender> BuildAdventOperations(const std::vector<WireRecord>& words,
    const WireRecord& header)
{
    const WireRecord* advent = FindRecord(words, "advent");
    const std::string mode = advent ? RecField(*advent, "mode") : std::string();
    // The mode rides in every id: a flip replaces the whole card list, and the differ must see
    // new nodes (and so speak) rather than the same ones.
    const std::string key = "advent/" + mode + "/";

    GraphBuilder b;
    int added = 0;
    auto addLine = [&](const std::string& id, const std::string& text) {
        if (text.empty())
            return;
        b.AddLabel(ControlId::Structural(key + id), [text]() { return text; });
        added++;
    };

    // Heading. The title rides as a context so a replaced page still speaks it.
    b.BeginStop("header");
    const std::string title = RecField(header, "title");
    const bool titled = !title.empty();
    if (titled)
        b.PushContext(title, "", /*positions*/ false);
    if (advent) {
        addLine("help", RecField(*advent, "help"));
        addLine("facility", JoinPhrases(JoinPhrases(RecField(*advent, "fac_label"),
                                            RecField(*advent, "fac_value")),
                                RecField(*advent, "fac_est")));
        addLine("retaliation", JoinPhrases(JoinPhrases(RecField(*advent, "ret_label"),
                                               RecField(*advent, "ret_value")),
                                   RecField(*advent, "ret_est")));
    }
    if (added == 0) {
        b.AddLabel(ControlId::Structural(key + "none"),
            []() { return std::string(Vocab::PopupNoText); });
    }
    if (titled)
        b.PopContext();

    // What pad X reveals: the FIRST affordable hidden card (the game's own pick, in card order),
    // and whether any hidden card is drawn at all (to tell "none" from "cannot afford").
    std::string firstRevealFace;
    bool anyHidden = false;

    // One stop per card, in the order BuildScreen drew them.
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "card")
            continue;
        const std::string index = RecField(rec, "index");
        const std::string state = RecField(rec, "state");
        if (state == "locked")
            anyHidden = true;
        const std::string base = "card/" + index + "/" + state + "/";
        b.BeginStop("card/" + index);
        // Empty-label context: a card is a few lines of prose and a control, and a position
        // stamp on a sentence ("status, 2 of 4") is noise (the mission blade's pattern).
        b.PushContext("", "", /*positions*/ false);
        int before = added;
        if (state == "locked") {
            // ONE node for the whole locked face. A stop speaks only the node it lands on, so with
            // the cost and the unlock caption on nodes of their own a Tab landed on the concealed
            // title alone - "Hidden Event" and nothing else - and the price sat a DDown away,
            // unannounced. The concealed title, the reveal cost and (only when the reveal is
            // affordable) the unlock caption are what the card draws, so they are one line; the
            // reveal verb stays its own button below it.
            addLine(base + "face",
                JoinPhrases(JoinPhrases(RecField(rec, "title"), RecField(rec, "cost")),
                    SansTitle(RecField(rec, "unlock"), RecField(rec, "title"))));
            if (RecField(rec, "canreveal") == "1") {
                std::string label = RecField(rec, "reveal");
                if (label.empty())
                    label = Vocab::AdventReveal();
                NodeVtable vt;
                vt.Type = &ButtonType();
                vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
                vt.Announcements.back().Kind = AnnouncementKinds::Label;
                // Read gScreen at activation: the handler runs from the input drain, a frame or
                // more after this render. The handler checks affordability itself.
                // The reveal flips this card to its open face under a NEW id, so the pressed
                // node vanishes and the kernel would park focus on whatever came before the
                // card (the High Alert card above it). Suggest the card's own open face: the
                // rerender after the action honours it, and the landing then speaks the card
                // the game just turned over. A refused reveal (cannot afford) changes nothing,
                // the suggestion names a node that does not exist, and the kernel drops it.
                const std::string openFace = key + "card/" + index + "/open/face";
                if (firstRevealFace.empty())
                    firstRevealFace = openFace;
                vt.OnActivate = [idx = atoi(index.c_str()), openFace]() {
                    if (GameUI::RevealDarkEvent(gScreen, idx))
                        gState.NextSuggestedMove = ControlId::Structural(openFace);
                };
                b.AddItem(ControlId::Structural(key + base + "reveal"), std::move(vt));
                added++;
            }
        } else {
            // ONE node for the whole open face, for the locked card's reason: a stop speaks only
            // the node it lands on, so separate title / status / summary / quote nodes read the
            // title alone on a Tab landing. The game draws no cost on an open card. A summary or
            // status that only repeats the title is dropped (SansTitle).
            std::string face = RecField(rec, "title");
            face = JoinPhrases(face, SansTitle(RecField(rec, "status"), RecField(rec, "title")));
            face = JoinPhrases(face, SansTitle(RecField(rec, "summary"), RecField(rec, "title")));
            face = JoinPhrases(face, JoinPhrases(RecField(rec, "quote"), RecField(rec, "author")));
            addLine(base + "face", face);
        }
        if (added == before) {
            // A card with no readable word is still a card the screen draws; say so.
            b.AddLabel(ControlId::Structural(key + base + "none"),
                []() { return std::string(Vocab::PopupNoText); });
        }
        b.PopContext();
    }

    // The verbs the screen offers: flip between pending and active events (only while an active
    // event exists, which the companion reports), and the way out.
    struct Action {
        std::string id;
        std::string label;
        int cmd;
    };
    std::vector<Action> actions;
    if (advent && RecField(*advent, "canflip") == "1") {
        std::string label = RecField(*advent, "flip");
        if (label.empty())
            label = mode == "active" ? Vocab::AdventShowPending() : Vocab::AdventShowActive();
        actions.push_back({"flip", label, GameUI::kCmdButtonY});
    }
    if (mode == "report")
        actions.push_back({"continue", Vocab::PopupContinue(), GameUI::kCmdEnter});
    else
        actions.push_back({"back", Vocab::ReportBack(), GameUI::kCmdButtonB});

    b.BeginStop("actions");
    b.StartRow();
    for (const Action& action : actions) {
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(action.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = [cmd = action.cmd]() { GameUI::SendScreenCommand(gScreen, cmd); };
        b.AddItem(ControlId::Structural(key + "action/" + action.id), std::move(vt));
    }
    b.EndRow();
    std::unique_ptr<GraphRender> render = b.Build();

    // NS-035: the pad's X and Y are the game's own commands on this screen
    // (UIAdventOperations.OnUnrealCommand: X reveals the first affordable hidden card while the
    // pending page shows, Y flips pending and active while an active event exists), but the Menu
    // layer sends X as Backspace (the focused node's secondary) and Y as Space (its tooltip) and
    // hides the real buttons, so both were silent. Every node answers them by sending the REAL
    // command through the screen's input path. No selection exists on this screen (the cards are
    // not focusable), so there is nothing to set first. Keyboard and mouse mode keep none of it.
    if (render && KeyboardGate::ControllerMode()) {
        const bool pending = mode != "active";
        const bool canFlip = advent && RecField(*advent, "canflip") == "1";
        for (GraphNode* node : render->Order) {
            if (!node)
                continue;
            node->Vtable.OnSecondary = [pending, anyHidden, firstRevealFace]() {
                if (!pending)
                    return; // the game's X does nothing on the active page either
                if (firstRevealFace.empty()) {
                    // The game answers with a sound; a sighted player sees the greyed price.
                    Narrator::Say(Narrator::Channel::Focus,
                        std::string(anyHidden ? Vocab::AdventRevealRefused : Vocab::AdventNoHidden));
                    gSecondarySelfSpoke = true;
                    return;
                }
                GameUI::SendScreenCommand(gScreen, GameUI::kCmdButtonX);
                // The reveal turns the card to its open face under a NEW id: land on it, so the
                // revealed event is what is read (the per-card Reveal button's rule, NS-107).
                gState.NextSuggestedMove = ControlId::Structural(firstRevealFace);
            };
            node->Vtable.OnTooltip = [canFlip]() {
                if (!canFlip) {
                    Narrator::Say(Narrator::Channel::Focus, std::string(Vocab::AdventNoActive));
                    return;
                }
                // The page's whole card list is replaced (the mode rides in every id), which the
                // differ speaks, exactly as for the Show Active / Show Pending button.
                GameUI::SendScreenCommand(gScreen, GameUI::kCmdButtonY);
            };
        }
    }
    return render;
}

std::unique_ptr<GraphRender> BuildPopup()
{
    // Nothing joins gFocus here — Flash-driven throughout: no panel the game will accept focus on.
    const std::vector<WireRecord> words = FetchCompanionRecords(kPopupReaderClass, "DescribePopup");
    if (words.empty())
        return nullptr;

    const WireRecord* header = FindRecord(words, "popup");
    const std::string screenClass = header ? RecField(*header, "class") : std::string();
    if (header && screenClass == "UIAdventOperations")
        return BuildAdventOperations(words, *header);

    // Message lines: the companion's own, plus — for UIAlert — the ones native reads back out of
    // the Flash panel, because that screen retains none (see GameUI::ReadAlertText).
    std::vector<std::string> lines;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "line")
            lines.push_back(RecField(rec, "text"));
    }

    std::vector<std::string> alertButtons;
    // Flash position of each alertButtons entry (0 = Button0 = UIAlert.Button1), so a button the
    // screen hides can be dropped without the survivors changing which key or handler they press.
    std::vector<int> alertSlots;
    std::string alertName;
    if (const WireRecord* alert = FindRecord(words, "alert")) {
        alertName = RecField(*alert, "name");
        const GameUI::AlertView view = GameUI::ReadAlertText(gScreen, RecField(*alert, "mcpath"),
            RecField(*alert, "symbol"), RecField(*alert, "name"));
        // The Flash reading leads: for every alert but the objective one the companion has
        // nothing, and where it DOES have something (ObjectiveUIHeaderText/BodyText) the panel
        // is showing the same words, so appending would say each of them twice.
        if (!view.lines.empty())
            lines = view.lines;
        alertButtons = view.buttons;
        alertSlots = view.buttonSlots;
        alertSlots.resize(alertButtons.size(), 0);
        // The icon-only second button (B / circle) answers no Flash text, so the read finds one
        // button where the screen draws two and the cancel is never announced or reachable.
        // The companion supplies the game's own caption (UIAlert.m_strIgnore) for exactly the
        // alerts that draw it; it is pressed through the same Escape the screen maps to
        // OnCancelClicked.
        const std::string cancel = RecField(*alert, "cancel");
        if (alertButtons.size() == 1 && !cancel.empty() && alertSlots[0] == 0) {
            alertButtons.push_back(cancel);
            alertSlots.push_back(1);
            // The capture would have taken the same caption as a message line (it was not a
            // known button then); the button says it now.
            if (!lines.empty() && lines.back() == cancel)
                lines.pop_back();
        }
        // ⛔ A Hide()n button keeps its Flash caption: BuildTrainingCompleteAlert hides "View
        // Soldier" when the Promotion screen is already in the stack and the text read still
        // answers it, so the pad player was offered a button the screen does not draw. The
        // companion reports which of the two UIButtons are hidden (the bit is meaningful on a
        // child BUTTON); the label is dropped here, AFTER the capture used it to match the
        // button words out of the prose.
        std::vector<std::string> shown;
        std::vector<int> shownSlots;
        for (size_t i = 0; i < alertButtons.size(); i++) {
            const bool hidden = RecField(*alert, alertSlots[i] == 0 ? "hide0" : "hide1") == "1";
            if (hidden)
                continue;
            shown.push_back(alertButtons[i]);
            shownSlots.push_back(alertSlots[i]);
        }
        alertButtons = std::move(shown);
        alertSlots = std::move(shownSlots);
    }

    // ⛔ NS-076: the promotion family paints UpdateData as title, rank, soldier name, class, the
    // new-ability caption, ability name, ability description (the headshot and class icon paths are
    // dropped by the capture). Landing on the title alone said "SOLDIER PROMOTED, 1 of 7" and left
    // the soldier two arrows away. The opening line is now the title, rank, name and class as ONE
    // line, in the game's own words; the three lines it absorbed stop being nodes of their own, so
    // nothing is said twice, and the ability lines keep their per-line arrowing. Guarded on the
    // exact seven-line shape: a mod or a deduplicated read that changes it keeps the plain lines.
    if ((alertName == "eAlert_TrainingComplete" || alertName == "eAlert_ClassEarned"
            || alertName == "eAlert_SoldierPromoted")
        && lines.size() == 7) {
        std::string lead = lines[0];
        for (size_t i = 1; i <= 3; i++)
            lead = JoinPhrases(lead, lines[i]);
        lines.erase(lines.begin() + 1, lines.begin() + 4);
        lines[0] = lead;
    }

    // NS-109: a new soldier or crew member is ONE alert per person in the game too (the HQ queues
    // one eAlert_NewStaffAvailable per NewCrewMembers entry), so four rookies stay four alerts.
    // Each paints UpdateData as the generic attention line, the title, the person and the bonus,
    // and the game frames the first as a banner over the other three. Heard as four arrow lines
    // times four alerts it was a wall; the attention banner is dropped and title, person and
    // bonus read as ONE line. Exact four-line shape only: a person with open staff slots feeds a
    // facility list ahead of the frame, and that alert keeps its plain lines.
    if ((alertName == "eAlert_NewStaffAvailable" || alertName == "eAlert_NewStaffAvailableSmall")
        && lines.size() == 4) {
        std::string lead = lines[1];
        for (size_t i = 2; i < 4; i++)
            lead = JoinPhrases(lead, lines[i]);
        lines.assign(1, lead);
    }

    // Identity carries the text, for the dialog recipe's reason: one popup can be replaced by
    // another between two polls (a callback raising the next alert in the queue), and without
    // the words in the key the differ would see the same node and stay silent about a message
    // the player has not heard.
    std::string key = screenClass + "\n";
    for (const std::string& line : lines)
        key += line + "\n";

    // The buttons. Their labels come from the companion when it has them and from Flash for an
    // alert; when neither does, the accept/cancel pair is still offered under the game's own
    // generic wording, because a modal a blind player cannot dismiss is worse than one that
    // reads badly.
    struct Choice {
        std::string label;
        int cmd;
    };
    std::vector<Choice> choices;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "button")
            continue;
        const std::string label = RecField(rec, "label");
        if (!label.empty())
            choices.push_back({label, atoi(RecField(rec, "cmd").c_str())});
    }
    // Flash order is Button0 = confirm, Button1 = cancel — the same order UIAlert's own
    // OnUnrealCommand maps Enter and Escape onto.
    // ⛔ Slot 1 (Flash Button1 = UIAlert.Button2, bound to OnCancelClicked by InitButton in
    // UIAlert.OnInit) is pressed through its handler, never through Escape. In controller mode
    // UIAlert.OnUnrealCommand SWALLOWS Escape and B whenever either button is hidden ("if we don't
    // tell the user they can exit using the back button, we can't allow it"), and a single-button
    // alert that draws its OK in slot 1 (BuildSitrepIntroAlert, BuildSoldierCompatibilityIntroAlert:
    // Button 0 queued empty, Button1.Hide()) was therefore undismissable: every key reached the
    // lone button as Escape. The one exception is eAlert_Objective, whose builder rebinds
    // Button2.OnClickedDelegate to TellMeMore (UIAlert.uc:1671), so its second button runs that.
    // Slot 0 keeps the Enter route, which carries the game's own affordability gates for Contact
    // and Outpost that a direct OnConfirmClicked call would skip; the promotion family is the
    // exception because its A and Enter go to OnCancelClicked and cannot reach the confirm button.
    const bool promotionAlert = alertName == "eAlert_TrainingComplete"
        || alertName == "eAlert_ClassEarned" || alertName == "eAlert_SoldierPromoted";
    // Strictly parallel to choices: one entry beside every choice, null where there is no verb.
    std::vector<const char*> verbs(choices.size(), nullptr);
    for (size_t i = 0; i < alertButtons.size(); i++) {
        const int slot = alertSlots[i];
        choices.push_back({alertButtons[i], slot == 0 ? GameUI::kCmdEnter : GameUI::kCmdEscape});
        const char* verb = nullptr;
        if (slot == 1)
            verb = alertName == "eAlert_Objective" ? "TellMeMore" : "OnCancelClicked";
        else if (promotionAlert)
            verb = "OnConfirmClicked";
        verbs.push_back(verb);
    }
    const bool fallbackChoices = choices.empty();
    if (choices.empty()) {
        choices.push_back({std::string(Vocab::PopupContinue()), GameUI::kCmdEnter});
        verbs.push_back(nullptr);
        choices.push_back({std::string(Vocab::PopupDismiss), GameUI::kCmdEscape});
        verbs.push_back(nullptr);
    }

    // Each choice's press, built once so a message line can carry the same one. The handler runs
    // from the input drain a frame or more after this render, so gScreen is read at activation,
    // never captured: the popup may already have been replaced.
    std::vector<std::function<void()>> presses;
    for (size_t i = 0; i < choices.size(); i++) {
        presses.push_back([cmd = choices[i].cmd, verb = verbs[i]]() {
            if (verb)
                GameUI::InvokeScreenVerb(gScreen, verb);
            else
                GameUI::SendScreenCommand(gScreen, cmd);
        });
    }
    // What the game's own A or Enter does on this screen, carried by every message line, so the
    // first A on arrival acts as it does for a sighted player instead of only walking to the
    // button (the Chosen alert and the Resistance Orders OK took two presses).
    //  - A UIAlert: Enter, sent to the screen. UIAlert.OnUnrealCommand puts FXS_BUTTON_A, Enter
    //    and Space in one branch that makes the choice itself: OnCancelClicked when Button2 is
    //    the selected navigation (a pad on an alert that shows only its slot-1 OK) and for the
    //    promotion family, the Contact/Outpost affordability gates, OnConfirmClicked otherwise
    //    (mouse-mode Enter). Sending the key keeps that decision the game's, in both modes.
    //  - Any other popup: only a button the companion says the screen presses with Enter. Never
    //    a cancel: UIProgressDialogue's abort is Escape-only and its A and Enter do nothing, so a
    //    line there carries no press at all; the generic accept/cancel fallback is a guess about
    //    an unknown screen and carries none either.
    std::function<void()> defaultPress;
    if (screenClass != "UIProgressDialogue") {
        if (!alertName.empty()) {
            defaultPress = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEnter); };
        } else if (!fallbackChoices) {
            for (size_t i = 0; i < choices.size(); i++)
                if (choices[i].cmd == GameUI::kCmdEnter && !verbs[i]) {
                    defaultPress = presses[i];
                    break;
                }
        }
    }

    // NS-111: a popup with real buttons opens ON its default button (the first one drawn: the
    // confirm of a pair, the lone OK), and its title and message are said ONCE, as the buttons'
    // context, the way the dialog recipe says its question. Arrowing never leaves the message
    // stop, and the covert confirm's "Begin action" sat on a stop only LB/RB reached. Not for the
    // generic Continue/Dismiss pair (a guess about an unknown screen) nor UIProgressDialogue
    // (nothing there answers A or Enter), and not when no text came back, where the no-text line
    // is the landing so the player hears that the popup is empty.
    const std::string title = header ? RecField(*header, "title") : std::string();
    const bool landOnButton = !fallbackChoices && !lines.empty() && screenClass != "UIProgressDialogue";
    std::string spoken;
    if (landOnButton)
        for (const std::string& line : lines)
            AppendPhrase(spoken, line, ". ");

    GraphBuilder b;
    b.BeginStop("message");

    // The screen's own title as a context rather than a node: a REPLACED popup gets no fresh
    // attach to speak a screen name with, so the heading has to ride in the node path to be
    // heard at all.
    if (!title.empty())
        b.PushContext(title, "", /*positions*/ false);
    // The message as a second context over BOTH stops, so the kernel's common-prefix rule says it
    // on the landing and stays silent on every move between the lines and the buttons after it;
    // an Up to a line reads that line alone. positions false keeps the lines unstamped, and the
    // buttons row stamps "1 of 2" regardless (a multi-item row always does).
    if (!spoken.empty())
        b.PushContext(spoken, "", /*positions*/ false);

    // ⛔ NO StartRow here, and that is the point: a control added outside an open row becomes its
    // OWN single-item row, so the message reads DOWN with Up/Down instead of across with
    // Left/Right. A message is prose stacked vertically on screen, not a strip of side-by-side
    // controls, and walking it sideways contradicts both the layout and the reading order.
    //
    // ⚠ WHAT IT DOES NOT DO IS DROP THE "N of M" STAMP — this comment used to claim it did, and
    // the claim cost the research report recipe a live defect ("СОВЕРШЕННО СЕКРЕТНО, 1 of 14").
    // Single-item rows are NOT exempt: StampPositions groups them by (Parent, StopKey, segment)
    // and stamps the group (GraphBuilder.cpp:414). The only thing suppressing the stamp here is
    // the PushContext above, whose `positions` false sets SuppressChildPositions — which is why
    // it is the right call for "СОЛДАТ ПОЛУЧИЛ НОВОЕ ЗВАНИЕ, 1 of 6" reading as a menu position
    // on something that is a sentence.
    //
    // ⚠ AND IT IS CONDITIONAL, so a popup whose title reads empty still stamps its message lines.
    // Unverified live; the fix is an empty-label context (the research report recipe carries the
    // worked version), not a second PushContext with invented words.
    auto addLine = [&](const std::string& idTail, std::string text) {
        NodeVtable vt;
        vt.Announcements.emplace_back([text = std::move(text)]() { return text; });
        vt.OnActivate = defaultPress;
        b.AddItem(ControlId::Structural(key + idTail), std::move(vt));
    };
    for (size_t i = 0; i < lines.size(); i++)
        addLine("line/" + std::to_string(i), lines[i]);
    if (lines.empty()) {
        // Recognised, but nothing readable came back. Say so rather than attaching an empty
        // graph: silence here is indistinguishable from "no popup", and the player still has to
        // press something to get out of it.
        addLine("line/none", std::string(Vocab::PopupNoText));
    }

    b.BeginStop("buttons");
    b.StartRow();
    for (size_t i = 0; i < choices.size(); i++) {
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(choices[i].label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = presses[i];
        b.AddItem(ControlId::Structural(key + "button/" + std::to_string(i)), std::move(vt));
    }
    b.EndRow();
    // Only two alerts in the whole family draw a strip — eAlert_Contact shows intel and
    // eAlert_Outpost shows supplies, both being the resource that alert is asking the player to
    // spend. Every other popup falls to UpdateResources' `default:` and hides it, so this adds
    // nothing there without the recipe needing to know the switch.
    AddResourceStop(b);
    // After the trailing stop, as the covert screen does, so the start never points across one.
    if (landOnButton && !choices.empty())
        b.SetStart(ControlId::Structural(key + "button/0"));
    return b.Build();
}

void* ProbePopup()
{
    const GameUI::PopupView view = GameUI::FindPopupScreen();
    // Focus is the readiness test the shell screens use; the finder has already refused anything
    // that is not topmost, inited and un-removed.
    return (view.screen && GameUI::IsScreenFocused(view.screen)) ? view.screen : nullptr;
}

// Just the word. The popup's own title and its message ride in the graph — as a context and as
// the message stop — so naming the screen only has to announce that a modal has appeared.
std::string PopupName()
{
    return Vocab::ScreenPopup;
}

// ---- the mission blade (UIMission family) — docs/mission-blade-recon.md ----
//
// The geoscape's commit-to-a-mission screen: one skeleton, 16 subclasses, and until now the
// single biggest unreadable surface left in the strategy layer (popup-inventory.md G2). The
// popup recipe's shape — lines to Tab through, then the buttons — fits it exactly, but its
// activation rule does not: here every subclass wires REAL delegates onto its buttons, and two
// controls exist that the screen-level keys can never reach (GOps' mission-selector buttons and
// the locked blades' Back button — both mouse-only in vanilla, recon §3). So activation is
// UIButton.Click() through the companion, which keeps the game's own visible/disabled gates and
// every side effect of the delegate the game bound.
//
// Words come from X2AccessMissionReader calling the SCREEN'S OWN getters (the read-the-screen
// precedence — GetMissionDescString even does the region param expansion), so every line is in
// the player's language and no re-derivation can drift from what the blade shows.

constexpr const char* kMissionReaderClass = "X2AccessMissionReader";

// ⛔ The extra key is the MISSION, not just the screen: the GOps blade rewrites MissionRef IN
// PLACE when a selector button switches the displayed op (OnMissionOneClicked → UpdateData, no
// widget respawn), so the pointer key alone would keep serving the previous mission's words.
WireCache gMissionBladeWords(kMissionReaderClass, "DescribeMissionBlade");

const std::vector<WireRecord>& FetchMissionBladeWords()
{
    return gMissionBladeWords.Get({gScreen}, GameUI::MissionBladeMissionId(gScreen));
}

// One outbound call with a single int — the covert-actions slot-verb shape. The companion
// resolves the screen fresh and Click()s the named button, so a stale index degrades to a no-op.
void ClickMissionBladeButton(int index)
{
    // A selector click repopulates the blade in place; the uniform verb rule (WireCache's
    // header) says invalidate by hand rather than trust the key — the helper does. Launch and
    // cancel close the screen, where Detach()'s InvalidateWireCaches covers it anyway.
    CallCompanionVerb(gMissionBladeWords, kMissionReaderClass, "ActivateMissionButton", index);
}

// The Golden Path intel purchase list (UIMission_GPIntelOptions, NS-038): one checkbox stop
// between the briefing and the buttons. State comes from the row's visible checkbox widget
// (never ours), the toggle is the game's own Enter-to-the-list path with the selection set
// first, and the press answers with the game's words: the row, checked or unchecked, disabled
// when it is already bought, then the screen's own available-intel and total-cost labels. The
// launch button stays in the buttons stop. The sitrep info button is mouse-only and unread.
void AddIntelOptionsStop(GraphBuilder& b, const std::string& key)
{
    const GameUI::IntelOptionsView view = GameUI::ReadMissionIntelOptions(gScreen);
    if (!view.valid || view.rows.empty())
        return;

    // "<label> <number>", through AppendPhrase: the game's labels may or may not end in a colon.
    std::string status;
    if (view.available >= 0 && !view.availableLabel.empty()) {
        status = view.availableLabel;
        AppendPhrase(status, std::to_string(view.available));
    }
    if (view.total >= 0 && !view.totalLabel.empty()) {
        std::string total = view.totalLabel;
        AppendPhrase(total, std::to_string(view.total));
        AppendPhrase(status, total);
    }

    b.BeginStop("intel");
    b.PushContext(view.optionsLabel, "", /*positions*/ true);
    for (const GameUI::OptionRow& row : view.rows) {
        ControlId id = ControlId::Referenced(row.handle, key + "intel/" + row.label);
        gFocus[id.StructuralKey] = FocusTarget{row.index, nullptr, false};

        const std::string stateWord = row.checked ? Vocab::Checked : Vocab::Unchecked;
        NodeVtable vt;
        vt.Type = &CheckboxType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.Announcements.emplace_back(NodeAnnouncement::Static(stateWord));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        vt.Announcements.back().Live = true;
        if (row.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        vt.StateText = [label = row.label, stateWord, disabled = row.disabled, status]() {
            std::string line = label;
            AppendPhrase(line, stateWord);
            if (disabled)
                AppendPhrase(line, std::string(Vocab::Disabled));
            AppendPhrase(line, status);
            return line;
        };
        vt.OnActivate = [index = row.index]() { GameUI::ToggleMissionIntelOption(gScreen, index); };
        b.AddItem(std::move(id), std::move(vt));
    }
    b.PopContext();
}

std::unique_ptr<GraphRender> BuildMissionBlade()
{
    // Nothing joins gFocus: RefreshNavigation keeps the game's own navigator, but its Enter
    // never consults it (the screen's OnUnrealCommand fires Button1 first — recon §3), so
    // pushing focus at the buttons would move a highlight no key can act on.
    const std::vector<WireRecord>& words = FetchMissionBladeWords();

    const WireRecord* header = FindRecord(words, "blade");
    const std::string screenClass = header ? RecField(*header, "class") : std::string();

    // Identity carries class + mission: a second blade replacing this one through the same
    // screen slot, or a GOps selector switching the mission in place, must read as NEW nodes to
    // the differ or the fresh words go unspoken (the popup recipe's reason).
    const std::string key =
        screenClass + "/" + std::to_string(GameUI::MissionBladeMissionId(gScreen)) + "/";

    GraphBuilder b;
    b.BeginStop("mission");

    // Empty-label context, the research report's worked pattern: the heading is the SCREEN NAME
    // (see MissionBladeName), spoken once on attach, and these lines are a briefing, not a menu
    // — "ЗАДАЧА…, 3 of 7" is a position stamp on a sentence. The empty label contributes no
    // words and no separator; only SuppressChildPositions.
    b.PushContext("", "", /*positions*/ false);

    int added = 0;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "line")
            continue;
        std::string text = RecField(rec, "text");
        if (text.empty())
            continue;
        // NS-083: in controller mode the game answers A on ANY row with the blade's primary button
        // (UIMission.OnUnrealCommand), so a warning row says what A will do. The primary button is
        // the first non-selector button on the wire, which is the one OnUnrealCommand fires.
        if (RecField(rec, "warn") == "1" && KeyboardGate::ControllerMode()) {
            for (const WireRecord& btn : words) {
                if (RecField(btn, "kind") != "button" || RecField(btn, "group") == "site")
                    continue;
                const std::string label = RecField(btn, "label");
                if (!label.empty())
                    text = JoinPhrases(text,
                        JoinPhrases(std::string(Vocab::MissionBladePadA), label));
                break;
            }
        }
        b.AddLabel(ControlId::Structural(key + "line/" + std::to_string(added)),
            [text]() { return text; });
        added++;
    }
    if (added == 0) {
        // Recognised the blade and got no words back. Say so — the screen still holds the
        // keyboard, and silence here is indistinguishable from no screen at all.
        b.AddLabel(ControlId::Structural(key + "line/none"),
            []() { return std::string(Vocab::MissionBladeNoText); });
    }

    b.PopContext(); // the buttons are controls, not briefing lines — they keep their positions
    if (screenClass == "UIMission_GPIntelOptions")
        AddIntelOptionsStop(b, key);
    b.BeginStop("buttons");
    b.StartRow();
    int buttons = 0;
    std::vector<const WireRecord*> sites;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "button")
            continue;
        const std::string label = RecField(rec, "label");
        if (label.empty())
            continue;
        // GOps' site selectors get a stop of their own below. CONFIRM comes first on the wire so
        // the Enter jump from a briefing line lands on the launch, the control A reaches for a
        // sighted pad player (X2AccessMissionReader.PushGOpsButtons).
        if (RecField(rec, "group") == "site") {
            sites.push_back(&rec);
            continue;
        }
        const int index = atoi(RecField(rec, "index").c_str());
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // The GOps CONFIRM names the site it launches - the TARGET SITE panel the button sits
        // under, which no other stop reads.
        const std::string target = JoinParts(rec, {"targetlabel", "target"});
        if (!target.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(target));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        vt.OnActivate = [index]() { ClickMissionBladeButton(index); };
        b.AddItem(ControlId::Structural(key + "button/" + std::to_string(index)), std::move(vt));
        buttons++;
    }
    if (buttons == 0) {
        // No live button came over the wire. The screen's own accept/cancel keys still work at
        // screen level (base OnUnrealCommand), so offer them under our generic pair — a blade a
        // blind player cannot leave is worse than one that reads badly.
        NodeVtable accept;
        accept.Type = &ButtonType();
        accept.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::PopupContinue()));
        accept.Announcements.back().Kind = AnnouncementKinds::Label;
        accept.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEnter); };
        b.AddItem(ControlId::Structural(key + "button/accept"), std::move(accept));
        NodeVtable cancel;
        cancel.Type = &ButtonType();
        cancel.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::PopupDismiss));
        cancel.Announcements.back().Kind = AnnouncementKinds::Label;
        cancel.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEscape); };
        b.AddItem(ControlId::Structural(key + "button/cancel"), std::move(cancel));
    }
    b.EndRow();

    // The GOps site selectors under the panel's own TARGET SITE(S) heading. The shown op is
    // Selected, which also makes it the stop's landing node - it is the stop's current item. A on
    // another site switches the blade to that op (its click, OnMission*Clicked); the mission
    // id in `key` then changes, so the whole blade reads as new and the switched op is heard.
    if (!sites.empty()) {
        const WireRecord* sitesRec = FindRecord(words, "sites");
        const std::string heading = sitesRec ? RecField(*sitesRec, "heading") : std::string();
        b.BeginStop("sites");
        if (!heading.empty())
            b.PushContext(heading, "", /*positions*/ true);
        for (const WireRecord* rec : sites) {
            const int index = atoi(RecField(*rec, "index").c_str());
            const bool selected = RecField(*rec, "selected") == "1";
            NodeVtable vt;
            vt.Type = &ButtonType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(RecField(*rec, "label")));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            if (selected) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Selected));
                vt.Announcements.back().Kind = AnnouncementKinds::Selected;
            }
            vt.OnActivate = [index]() { ClickMissionBladeButton(index); };
            // A on the op already shown changes nothing in the game; say it is the selected one
            // rather than leave the press silent.
            vt.StateText = [selected]() {
                return selected ? std::string(Vocab::Selected) : std::string();
            };
            b.AddItem(ControlId::Structural(key + "site/" + std::to_string(index)), std::move(vt));
        }
        if (!heading.empty())
            b.PopContext();
    }
    return b.Build();
}

// The blade's own localized heading plus the region — "ОТВЕТНЫЙ УДАР, Восточная Африка" — read
// off the wire the way CovertActionsName reads its header. The lines below carry no repeat of
// it (their context label is empty), so it is spoken exactly once.
std::string MissionBladeName()
{
    const WireRecord* header = FindRecord(FetchMissionBladeWords(), "blade");
    if (!header)
        return Vocab::ScreenMissionBlade;
    const std::string name =
        JoinPhrases(RecField(*header, "title"), RecField(*header, "region"));
    return name.empty() ? std::string(Vocab::ScreenMissionBlade) : name;
}

// ---- the Skyranger-arrived prompt (UISkyrangerArrives) — docs/surfaces/strategy.md ----
//
// The last stop before a mission loads: the Skyranger has reached the pin, and the game asks
// once more — begin, or turn back. Two stops: the right blade's heading and paragraph, then the
// buttons. Every word is X2AccessSkyrangerReader's (the class's own localized defaults and its
// GetOpName getter); the recipe lays them out and sends the screen's own keys.

constexpr const char* kSkyrangerReaderClass = "X2AccessSkyrangerReader";
WireCache gSkyrangerArrivesWords(kSkyrangerReaderClass, "DescribeSkyrangerArrives");

// ⛔ The screen STAYS UP after ConfirmMission (X2AccessSkyrangerReader's header) while it is no
// longer the top of the stack, so the companion, which resolves GetCurrentScreen, answers nothing
// and the rebuild used to speak "reader unavailable" between "Skyranger arrived" and the
// briefing. The last good words are kept for the same screen instance; the failure line is for a
// screen that never produced any. Only the pointer is compared, never dereferenced.
const std::vector<WireRecord>& FetchSkyrangerArrivesWords()
{
    static std::vector<WireRecord> lastGood;
    static void* lastScreen = nullptr;
    static unsigned lastEpoch = 0;
    const std::vector<WireRecord>& fresh = gSkyrangerArrivesWords.Get({gScreen});
    // Detach() invalidates every wire cache, which also drops the kept words: a new screen landing
    // on a freed address must never voice the previous mission's text.
    if (lastEpoch != WireCache::Epoch()) {
        lastEpoch = WireCache::Epoch();
        lastScreen = nullptr;
    }
    if (lastScreen != static_cast<void*>(gScreen)) {
        lastGood.clear();
        lastScreen = gScreen;
    }
    if (!fresh.empty()) {
        lastGood = fresh;
        return fresh;
    }
    return lastGood;
}

std::unique_ptr<GraphRender> BuildSkyrangerArrives()
{
    const std::vector<WireRecord>& words = FetchSkyrangerArrivesWords();

    GraphBuilder b;
    bool landOnButton = false;
    std::string op, body;
    if (const WireRecord* mission = FindRecord(words, "mission")) {
        op = RecField(*mission, "op");
        body = RecField(*mission, "body");
    }
    // A developer error is never speech: with no words at all the stop is simply left out (the
    // buttons below still stand, with their generic pair) and the reason is logged.
    if (op.empty() && body.empty()) {
        LOG_WARN("Skyranger arrives: the companion returned no mission words (screen not the current"
                 " one yet, or the reader is missing); the prompt reads its buttons only");
    } else {
        // NS-111: with the screen's own buttons on the wire the prompt opens ON the first one
        // (begin the mission), and the operation and its body are said once as the context of
        // both stops, as the popup recipe does. Without them (the generic pair is a guess) the
        // stop keeps its empty context and the landing stays on the text.
        bool realButtons = false;
        for (const WireRecord& rec : words)
            if (RecField(rec, "kind") == "button" && !RecField(rec, "label").empty())
                realButtons = true;
        landOnButton = realButtons;
        std::string spoken;
        if (landOnButton) {
            AppendPhrase(spoken, op, ". ");
            AppendPhrase(spoken, body, ". ");
        }
        b.BeginStop("mission");
        b.PushContext(spoken, "", /*positions*/ false);
        if (!op.empty())
            b.AddLabel(ControlId::Structural("skyranger/op"), [op]() { return op; });
        if (!body.empty())
            b.AddLabel(ControlId::Structural("skyranger/body"), [body]() { return body; });
        if (!landOnButton)
            b.PopContext();
    }

    // The buttons: begin the mission on Enter, return to the Avenger on Escape — both through
    // the screen's own OnUnrealCommand. The companion emits the cancel button only while the
    // game shows it (the tutorial's first mission and no-back-out sources hide it). Labels are
    // the companion's; the generic pair stands in when it answered nothing, because a prompt a
    // blind player cannot answer is worse than one that reads badly — and Escape on a hidden
    // cancel is harmless, OnCancelClicked re-runs the same guard.
    struct Choice {
        std::string label;
        int cmd;
    };
    std::vector<Choice> choices;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "button")
            continue;
        const std::string label = RecField(rec, "label");
        if (!label.empty())
            choices.push_back({label, atoi(RecField(rec, "cmd").c_str())});
    }
    if (choices.empty()) {
        choices.push_back({std::string(Vocab::PopupContinue()), GameUI::kCmdEnter});
        choices.push_back({std::string(Vocab::PopupDismiss), GameUI::kCmdEscape});
    }
    b.BeginStop("buttons");
    b.StartRow("skyranger/buttons");
    for (size_t i = 0; i < choices.size(); i++) {
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(choices[i].label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = [cmd = choices[i].cmd]() { GameUI::SendScreenCommand(gScreen, cmd); };
        b.AddItem(ControlId::Structural("skyranger/button/" + std::to_string(i)), std::move(vt));
    }
    b.EndRow();
    if (landOnButton)
        b.SetStart(ControlId::Structural("skyranger/button/0"));
    return b.Build();
}

// The left blade — "Skyranger, landing procedure initiated" in the player's language — is the
// screen's name; the right blade's operation name is the first stop, so it is spoken once.
std::string SkyrangerArrivesName()
{
    return NameFromHeader(FetchSkyrangerArrivesWords(), Vocab::ScreenSkyrangerArrivesFallback);
}

// ---- covert actions (UICovertActions) — docs/covert-actions-recon.md ----
//
// The WOTC core strategy loop, and the screen where the mod earns the most per node. Vanilla
// leaves a mouse+keyboard player able to READ nothing but the row names and able to PRESS neither
// of the two controls that matter: CONFIRM ACTION is DisableNavigation()ed with its only key path
// on FXS_BUTTON_X, and EDIT loadout on FXS_BUTTON_Y — both gamepad-only constants with no
// keyboard binding in any input section. So this is not narration over something that works; like
// the debris room, it is what makes the screen operable at all.
//
// SIX STOPS in the page's own order — list, card, faction, risks, slots, confirm — and focus
// STARTS on the list, where the game itself puts it (BuildScreen ends with
// Navigator.SetSelected(List)). The card is a stop of its own rather than parts folded onto each
// row for the commodity list's reason: a narrative is a paragraph and a list is fifteen entries,
// so folding one into the other makes every arrow press a paragraph.
//
// ⛔ THE GAME'S OWN SLOT MODE IS SKIPPED. Enter on a row calls SelectStaffSlots(), which rewires
// the screen's navigator into a 2×2 grid with its own Escape meaning. Our recipe owns the arrows,
// so the slots are ordinary nodes in one graph and activation goes straight to the slot object's
// HandleClick through the companion. Geometry is not information: four cards read better as four
// rows than as a square, and inheriting a second input mode buys nothing.
//
// ⛔ WHILE EVERY SLOT IS EMPTY, A ROW HAS NO Enter. Selecting IS the action there — the focus
// write-back drives UIList::SetSelectedIndex, which fires SelectedItemChanged and repopulates
// every other stop — so an Enter would have to mean something else, and the only thing vanilla
// gives it is the slot mode above. Tab is the way on to the slots.
//
// ⛔ ONCE A SLOT IS FILLED, THE LIST STOPS SELECTING. SelectedItemChanged empties the outgoing
// action's slots, and to a sighted player that takes a deliberate click on another row; to us it
// was one stray arrow. So while anyone is assigned, arrows only BROWSE the rows (no write-back),
// the committed action says "selected", and Enter on another row is the switch. Nothing is lost
// by not repopulating while browsing: the card, risks and slots stay those of the committed
// action, which is exactly what CONFIRM would launch (it reads the screen's own ActionRef).

constexpr const char* kCovertActionReaderClass = "X2AccessCovertActionReader";

// Keyed on the row pointers AND on the selected action, the commodity list's rule exactly: every
// panel on this screen is the selected action's shadow (SelectedItemChanged repopulates the card,
// the faction panel, the risks and all four slots), so a pointer-only key would describe the
// action the player just left. The extra is the ACTION's ObjectID rather than the list index —
// same identity the companion joins on, and it survives the list reordering under us.
WireCache gCovertActionWords(kCovertActionReaderClass, "DescribeCovertActions");

const std::vector<WireRecord>& FetchCovertActionWords(const GameUI::CovertActionsView& view)
{
    return FetchWordsKeyedOnRows(gCovertActionWords, view.screen, view.rows, view.actionId);
}

// One outbound call with a single int, the personnel verbs' shape. Both slot verbs resolve the
// screen themselves and gate on the slot's own IsDisabled, so there is nothing to pass but the
// index — which is the ActionSlots array index the companion emitted.
void CallCovertActionSlotVerb(const char* funcName, int index)
{
    // Both verbs change the slots — one opens the personnel picker and the other the armory, and
    // clearing a slot rewrites the card and the risks in place without respawning a single row.
    // The pointer key cannot see any of that, so the helper's by-hand invalidation is the point.
    CallCompanionVerb(gCovertActionWords, kCovertActionReaderClass, funcName, index);
}

const WireRecord* FindCovertRow(const std::vector<WireRecord>& words, int actionId)
{
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "row" && atoi(RecField(rec, "action").c_str()) == actionId)
            return &rec;
    }
    return nullptr;
}

// How many staff slots currently hold somebody — the input to the one warning this surface adds.
int CountStaffedSlots(const std::vector<WireRecord>& words)
{
    int staffed = 0;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "slot" && RecField(rec, "slot") == "staff"
            && RecField(rec, "state") == "good")
            staffed++;
    }
    return staffed;
}

using CovertClock = std::chrono::steady_clock;

// When A on another row switched the action while soldiers were staffed (the game clears the old
// action's slots and costs on the switch), zero for none. Read once by the committed row's
// StateText, the activation's answer, inside the window.
CovertClock::time_point gCovertSwitchClearedAt{};
constexpr auto kCovertSwitchWindow = std::chrono::seconds(3);

// The action list. Two structural levels of context: the list's own heading, and a faction
// grouping inside it — both non-focusable, because the game makes them so as well
// (listHeader.DisableNavigation(), UICovertActions.uc:364). `head` arrives per row and is the
// heading the game would DRAW above it, so the grouping is the screen's own rather than ours.
void BuildCovertActionList(GraphBuilder& b, const GameUI::CovertActionsView& view,
    const std::vector<WireRecord>& words, ControlId& start)
{
    if (view.rows.empty())
        return;

    const WireRecord* screenRec = FindRecord(words, "screen");
    const std::string listHeader = screenRec ? RecField(*screenRec, "listheader") : std::string();
    // The browse-only mode in the header: a stray arrow must not cost the squad.
    const bool guarded = CountStaffedSlots(words) > 0;

    b.BeginStop("actions");
    bool listContext = false;
    if (!listHeader.empty()) {
        b.PushContext(listHeader, "", /*positions*/ false);
        listContext = true;
    }

    bool factionContext = false;
    for (const GameUI::CovertActionRow& row : view.rows) {
        const WireRecord* rec = FindCovertRow(words, row.actionId);
        const std::string head = rec ? RecField(*rec, "head") : std::string();
        if (!head.empty()) {
            if (factionContext)
                b.PopContext();
            b.PushContext(head, "", /*positions*/ true);
            factionContext = true;
        }

        // Keyed on the ACTION, not the row's position: the list is sorted four times over and a
        // started action is moved to the top, so an index key would rebadge a different operation
        // as "the same control" the moment anything changed.
        ControlId id = ControlId::Referenced(
            row.handle, "covert/row/" + std::to_string(row.actionId));
        const bool committed = row.actionId == view.actionId;
        if (!guarded)
            gFocus[id.StructuralKey] = FocusTarget{row.index, nullptr, false, nullptr};

        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(row.label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;

        if (row.disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            // The game's own tooltip text, re-derived rather than read off ButtonBG — it is one
            // of exactly two localized sentences and the companion knows which applies.
            const std::string reason = rec ? RecField(*rec, "reason") : std::string();
            if (!reason.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(reason));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }
        }

        // The card's reward and duration for THIS action, so they are heard while choosing
        // rather than only after RB to the card stop. Per-row on the wire (the card describes the
        // selected action only); the labels are the screen's own, from its record.
        if (rec) {
            const std::string reward = RecField(*rec, "reward");
            if (!reward.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(JoinPhrases(
                    screenRec ? RecField(*screenRec, "rewardlabel") : std::string(), reward)));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            const std::string duration = RecField(*rec, "duration");
            if (!duration.empty()) {
                const char* durKey
                    = RecField(*rec, "started") == "1" ? "remaininglabel" : "durlabel";
                vt.Announcements.emplace_back(NodeAnnouncement::Static(JoinPhrases(
                    screenRec ? RecField(*screenRec, durKey) : std::string(), duration)));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
        }

        // Browsing, focus and selection part ways, so the committed row has to say which it is.
        // While the list selects, focus IS the selection and the word would be noise on every row.
        // ⚠ Kind Selected also makes it the stop's landing node — right here, where it is the
        // action the rest of the screen describes.
        if (guarded && committed) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Selected));
            vt.Announcements.back().Kind = AnnouncementKinds::Selected;
        }

        // Enter on another row is the switch, and only while browsing — see the header. The
        // index is the list's own, the same one the write-back uses when the list selects.
        if (guarded && !committed) {
            vt.OnActivate = [index = row.index]() {
                // SelectedItemChanged runs ClearSlots on the action being left: every soldier
                // comes off it and every paid cost is refunded, which a sighted player sees as
                // the slots emptying. The switch is only offered while something is staffed
                // (guarded), so the switch always clears something.
                if (GameUI::SetCovertActionSelection(GameUI::ReadCovertActions(gScreen), index))
                    gCovertSwitchClearedAt = CovertClock::now();
            };
        }
        // What a switch answers with: the rebuilt row, now committed, and what the switch cleared.
        // Spoken only after an activation, so it costs nothing on a row without one.
        vt.StateText = [committed]() {
            if (!committed)
                return std::string();
            std::string text(Vocab::Selected);
            if (gCovertSwitchClearedAt != CovertClock::time_point{}
                && CovertClock::now() - gCovertSwitchClearedAt < kCovertSwitchWindow)
                AppendPhrase(text, std::string(Vocab::CovertStaffCleared));
            gCovertSwitchClearedAt = {};
            return text;
        };

        // Space still reads the row's own hover tooltip, which is where SetDisabled parked the
        // refusal for a sighted player.
        vt.OnTooltip = ListItemTooltipAction(row.handle);

        if (!start.IsValid() && committed)
            start = id;
        b.AddItem(std::move(id), std::move(vt));
    }

    if (factionContext)
        b.PopContext();
    if (listContext)
        b.PopContext();
}

// The detail card and the faction panel — read-only lines, one node each, in the page's order.
// Every label here is the screen's own localized header rather than a word of ours.
void BuildCovertActionCard(GraphBuilder& b, const std::vector<WireRecord>& words)
{
    const WireRecord* card = FindRecord(words, "card");
    if (!card)
        return;

    b.BeginStop("card");
    int line = 0;
    auto say = [&](const std::string& text) {
        if (text.empty())
            return;
        b.AddLabel(ControlId::Structural("covert/card/" + std::to_string(line++)),
            [text]() { return text; });
    };

    say(RecField(*card, "name"));
    // The lock reason rides straight after the name, where the screen draws it over the card —
    // it is the answer to "why can I not run this", and burying it under a paragraph of narrative
    // would be answering it after the question stopped mattering.
    say(JoinParts(*card, {"locklabel", "lockreason"}));
    say(JoinParts(*card, {"durlabel", "duration"}));
    say(JoinParts(*card, {"rewardlabel", "reward", "rewarddetails"}));
    say(JoinParts(*card, {"loclabel", "location"}));
    say(RecField(*card, "narrative"));

    const WireRecord* faction = FindRecord(words, "faction");
    if (faction) {
        b.BeginStop("faction");
        b.AddLabel(ControlId::Structural("covert/faction"),
            [text = JoinParts(*faction, {"title", "name", "inflabel", "influence"})]() {
                return text;
            });
    }
}

// The risk rows. A LIST, not a GraphSheet: two facts per row, no column headings drawn anywhere,
// and "Soldier captured, moderate" is a complete sentence. ⚠ Every risk GetRisksStrings returns is
// emitted, which is more than the screen draws — see the companion's own note and
// docs/covert-actions-recon.md §6.1 for why that asymmetry is deliberate.
void BuildCovertActionRisks(GraphBuilder& b, const std::vector<WireRecord>& words)
{
    const WireRecord* screenRec = FindRecord(words, "screen");
    const WireRecord* ambush = FindRecord(words, "ambush");
    bool any = false;
    bool context = false; // tracked rather than re-derived: the pop must match the push exactly

    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "risk")
            continue;
        if (!any) {
            b.BeginStop("risks");
            const std::string title
                = screenRec ? RecField(*screenRec, "risktitle") : std::string();
            if (!title.empty()) {
                b.PushContext(title, "", /*positions*/ true);
                context = true;
            }
            any = true;
        }
        b.AddLabel(ControlId::Structural("covert/risk/" + RecField(rec, "index")),
            [text = JoinParts(rec, {"label", "level"})]() { return text; });
    }

    if (any) {
        // The ambush warning is a paragraph the game prints under the rows, and it is the one
        // that changes what a player DOES (it is why the EDIT verb exists on a slot at all), so
        // it lives inside the risk group rather than after it.
        if (ambush) {
            b.AddLabel(ControlId::Structural("covert/ambush"),
                [text = RecField(*ambush, "text")]() { return text; });
        }
        if (context)
            b.PopContext();
    }
}

// ---- what a press on this screen did, said once ----
//
// The game answers every one of these with a changed card at most: paying a cost or clearing a
// soldier rewrites the slot in place, adding a soldier happens on the personnel picker the slot
// pushes, and CONFIRM ACTION raises the confirm alert whose accept starts the action and closes
// this screen without a word. A sighted player sees the card change or the screen go; these say it.

constexpr auto kCovertPendingWindow = std::chrono::minutes(3);

// A staff slot pressed while empty: its outcome is known only when this screen comes back from the
// picker, so it is judged in BuildCovertActions on the first build that can read the slot.
struct PendingCovertSlot {
    bool active = false;
    int index = -1;
    int actionId = 0;
    CovertClock::time_point start{};
};
PendingCovertSlot gPendingCovertSlot;

// CONFIRM ACTION pressed: judged by WatchPendingCovertLaunch once THIS screen instance has left
// the stack (the confirm alert sits above it while open; accepting closes it, cancelling does not).
struct PendingCovertLaunch {
    bool active = false;
    CovertClock::time_point start{};
    void* screen = nullptr; // compared against the stack's entries only, never dereferenced
    // When readable walks first stopped finding the screen with no popup up; zero while it is
    // still there. The verdict waits out kCovertGoneSettle from here: one walk taken while the
    // confirm alert was being pushed missed the screen 80 ms after the press, and the watch
    // decided "left without starting" before the alert had even opened.
    CovertClock::time_point goneSince{};
};
constexpr auto kCovertGoneSettle = std::chrono::milliseconds(500);
PendingCovertLaunch gPendingCovertLaunch;

const WireRecord* FindCovertSlot(const std::vector<WireRecord>& words, int index)
{
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "slot" && atoi(RecField(rec, "index").c_str()) == index)
            return &rec;
    }
    return nullptr;
}

void CovertSlotPress(int index)
{
    const GameUI::CovertActionsView view = GameUI::ReadCovertActions(gScreen);
    const std::vector<WireRecord> before = FetchCovertActionWords(view);
    const WireRecord* rec = FindCovertSlot(before, index);
    const std::string kind = rec ? RecField(*rec, "slot") : std::string();
    const std::string state = rec ? RecField(*rec, "state") : std::string();
    const std::string label = rec ? RecField(*rec, "label") : std::string();

    CallCovertActionSlotVerb("ClickCovertActionSlot", index);

    // Uncached on purpose: when the press pushed the picker the current screen is no longer this
    // one, the answer is empty, and an empty answer must not be cached under these rows.
    const std::vector<WireRecord> after
        = FetchCompanionRecords(kCovertActionReaderClass, "DescribeCovertActions");
    const WireRecord* now = FindCovertSlot(after, index);
    if (!now) {
        if (kind == "staff" && state != "good") {
            gPendingCovertSlot = {true, index, view.actionId, CovertClock::now()};
            LOG_INFO("MenuNavigator: covert slot %d opened the picker, watching", index);
        }
        return;
    }
    const std::string stateNow = RecField(*now, "state");
    if (label.empty())
        return;
    if (kind == "staff" && state == "good" && stateNow != "good")
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::CovertSlotCleared, label));
    else if (kind == "cost" && state != "good" && stateNow == "good")
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::CovertCostPaid, label));
    else if (kind == "cost" && state == "good" && stateNow != "good")
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::CovertCostRefunded, label));
}

// Back from the picker: the slot now names the soldier, or is still empty (the player backed out).
void SpeakPendingCovertSlot(const GameUI::CovertActionsView& view,
    const std::vector<WireRecord>& words)
{
    if (!gPendingCovertSlot.active)
        return;
    if (CovertClock::now() - gPendingCovertSlot.start > kCovertPendingWindow
        || view.actionId != gPendingCovertSlot.actionId) {
        LOG_INFO("MenuNavigator: pending covert slot dropped (timed out or action changed)");
        gPendingCovertSlot = {};
        return;
    }
    const WireRecord* rec = FindCovertSlot(words, gPendingCovertSlot.index);
    if (!rec)
        return; // not readable yet: the picker may still be on top
    gPendingCovertSlot = {};
    const std::string label = RecField(*rec, "label");
    if (RecField(*rec, "state") == "good" && !label.empty()) {
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::CovertSlotAssigned, label));
        LOG_INFO("MenuNavigator: covert slot assigned: %s", label.c_str());
    } else {
        LOG_INFO("MenuNavigator: covert picker closed without an assignment");
    }
}

// The four slot cards, flattened to four rows. Each carries the whole card as parts — what the
// slot wants, what filling it earns, what the button will do — because a slot is one thing with
// one name, which is exactly the case a flat readout loses nothing on.
void BuildCovertActionSlots(GraphBuilder& b, const std::vector<WireRecord>& words)
{
    bool any = false;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "slot")
            continue;
        if (!any) {
            b.BeginStop("slots");
            any = true;
        }

        const int index = atoi(RecField(rec, "index").c_str());
        const bool disabled = RecField(rec, "state") == "disabled";
        const std::string edit = RecField(rec, "button2");

        NodeVtable vt;
        vt.Type = &ButtonType();
        // req + fame + the slot's own name: "REQUIRED: FAMOUS Ranger", or just the soldier's
        // rank and name once somebody is standing in it. Joined here, from parts the companion
        // kept separate, so a part CleanText reduced to nothing leaves no separator behind.
        vt.Announcements.emplace_back(
            NodeAnnouncement::Static(JoinParts(rec, {"req", "fame", "label"})));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;

        const std::string reward = RecField(rec, "reward");
        if (!reward.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(reward));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }

        if (disabled) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
            const std::string why = RecField(rec, "unavailable");
            if (!why.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(why));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }
        } else {
            // The button's own label is what Enter will DO, so it is announced rather than
            // implied — "+ ADD SOLDIER" and "CLEAR" are the same node in two different states.
            const std::string button = RecField(rec, "button");
            if (!button.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(button));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            vt.OnActivate = [index]() { CovertSlotPress(index); };
        }

        // ⛔ EDIT is FXS_BUTTON_Y in vanilla — gamepad-only — so without this the loadout of a
        // soldier about to walk into a Chosen ambush is unreachable from a keyboard. Announced
        // as well as bound: an unadvertised verb is one nobody presses.
        if (!edit.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(edit));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
            // Controller mode: Backspace is the pad's X, which launches from every node (NS-096),
            // so EDIT rides pad Y, the Space that reads a tooltip. A slot has no tooltip, so Y is
            // free on this node. The game's own Y (FXS_BUTTON_Y -> EditSoldierLoadout) works only
            // inside its slot-selection mode, which this recipe never enters, so the slot's own
            // handler is called, the same HandleClick("theButton2") that path ends in.
            auto editSlot = [index]() { CallCovertActionSlotVerb("EditCovertActionLoadout", index); };
            if (KeyboardGate::ControllerMode())
                vt.OnTooltip = editSlot;
            else
                vt.OnSecondary = editSlot;
        }

        b.AddItem(ControlId::Structural("covert/slot/" + std::to_string(index)), std::move(vt));
    }
}

// CONFIRM ACTION. `viaPadX` is the pad's X: it goes through the screen's OWN input path (the
// screen's OnUnrealCommand answers FXS_BUTTON_X with OnLaunchClicked, UICovertActions.uc:1087), as
// the save screen's delete does. The CONFIRM stop's Enter clicks the button, the same handler.
// The game's X is silent when CanBeginAction refuses (a required slot empty, a cost unaffordable) or
// the button is hidden (an action already running, influence unmet), so the refusal is SAID here
// from what the screen exposes: the button's label and its disabled state, or the card's lock line.
void LaunchCovertAction(bool viaPadX)
{
    if (viaPadX && !KeyboardGate::ControllerMode())
        return;
    const GameUI::CovertActionsView live = GameUI::ReadCovertActions(gScreen);
    if (viaPadX && (!live.launch || live.launchDisabled)) {
        const std::vector<WireRecord>& words = FetchCovertActionWords(live);
        std::string line;
        if (live.launch) {
            const WireRecord* rec = FindRecord(words, "confirm");
            line = rec ? RecField(*rec, "label") : std::string();
            AppendPhrase(line, std::string(Vocab::Disabled));
        } else if (const WireRecord* card = FindRecord(words, "card")) {
            line = JoinParts(*card, {"locklabel", "lockreason"});
        }
        if (!line.empty()) {
            Narrator::Say(Narrator::Channel::Focus, line);
            gSecondarySelfSpoke = true;
        }
        LOG_INFO("MenuNavigator: covert launch by pad X refused (button %s)",
            live.launch ? "disabled" : "hidden");
        return;
    }
    // Remembered BEFORE the press: the alert it raises takes the current screen.
    GameUI::CallCompanion(kCovertActionReaderClass, "RememberCovertLaunch", nullptr, nullptr);
    if (viaPadX)
        GameUI::SendScreenCommand(live.screen, GameUI::kCmdButtonX);
    else
        GameUI::ActivateCovertActionLaunch(live);
    gPendingCovertLaunch = {true, CovertClock::now(), live.screen};
    LOG_INFO("MenuNavigator: covert launch pressed%s, watching for the start",
        viaPadX ? " (pad X)" : "");
}

std::unique_ptr<GraphRender> BuildCovertActions()
{
    const GameUI::CovertActionsView view = GameUI::ReadCovertActions(gScreen);
    const std::vector<WireRecord>& words = FetchCovertActionWords(view);
    SpeakPendingCovertSlot(view, words);

    GraphBuilder b;
    ControlId start;

    BuildCovertActionList(b, view, words, start);
    BuildCovertActionCard(b, words);
    BuildCovertActionRisks(b, words);
    BuildCovertActionSlots(b, words);

    // ⛔ The confirm node exists only while the GAME is showing the button. UpdateData hides it
    // outright when another action is running or influence is unmet, and a stop over a hidden
    // control would offer a verb that cannot fire — the card's lock line is what says why in
    // that state, and it is already there.
    if (view.launch) {
        const WireRecord* rec = FindRecord(words, "confirm");
        b.BeginStop("confirm");
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(
            rec ? RecField(*rec, "label") : std::string()));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (view.launchDisabled) {
            // CanBeginAction() said no — a required slot is empty, or the total cost is
            // unaffordable. The game states neither in words anywhere, so the node reports the
            // refusal and the slots above it are where the reason is readable.
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        } else {
            vt.OnActivate = []() { LaunchCovertAction(/*viaPadX*/ false); };
        }
        b.AddItem(ControlId::Structural("covert/confirm"), std::move(vt));
    }

    // ⛔ Before SetStart, not after: the landing node is one of the nodes above, and adding a
    // trailing stop afterwards would leave the start pointing across a stop boundary.
    AddResourceStop(b);
    if (start.IsValid())
        b.SetStart(start);
    std::unique_ptr<GraphRender> render = b.Build();

    // NS-096: the pad's X is CONFIRM ACTION on this screen (the game's own hint), but the Menu layer
    // sends X as Backspace and hides the real X, and Backspace is the focused node's secondary verb.
    // So in controller mode every node that has no secondary of its own (a slot's EDIT keeps its own:
    // the pad has no other key for it) gets the launch as its secondary, and X works wherever focus
    // is. Keyboard and mouse mode keep none: Backspace stays the game's, and Enter on the CONFIRM
    // stop is the keyboard's launch.
    if (render && KeyboardGate::ControllerMode()) {
        for (GraphNode* node : render->Order) {
            if (node && !node->Vtable.OnSecondary)
                node->Vtable.OnSecondary = []() { LaunchCovertAction(/*viaPadX*/ true); };
        }
    }
    return render;
}

// ⚠ No second focus test here, unlike the choose-facility probe's: FindCovertActionsScreen already
// applies it, and GameUI::IsScreenFocused is a null-guarded IsFocusedRaw — the same predicate.
// The test is what keeps this recipe standing down under the personnel picker a slot opens, the
// armory the EDIT verb opens, and the confirm popup, all of which push ON TOP of this screen.
void* ProbeCovertActions()
{
    return GameUI::FindCovertActionsScreen();
}

std::string CovertActionsName()
{
    const GameUI::CovertActionsView view = GameUI::ReadCovertActions(gScreen);
    const WireRecord* rec = FindRecord(FetchCovertActionWords(view), "screen");
    const std::string header = rec ? RecField(*rec, "header") : std::string();
    return header.empty() ? std::string(Vocab::ScreenCovertActions()) : header;
}

// ⛔ Read the destructive-selection note in game_ui.h before touching this. Driving the list is
// what repopulates every other stop, so it is not optional — but it also empties the OUTGOING
// action's slots, which is why the row carries its warning while it still has something to lose.
bool SetCovertActionListIndex(void* screen, int index)
{
    return GameUI::SetCovertActionSelection(GameUI::ReadCovertActions(screen), index);
}

// ---- the covert action report (UICovertActionReport) — docs/covert-actions-recon.md §8b ----
//
// The result screen of the loop the covert-actions recipe opens — game_ui_strategy.h for what it
// retains and the one ⛔ (Escape is Continue). Vanilla's keyboard is complete here, Enter, Space
// and Escape all continuing; what it lacks is every WORD: the card and the faction panel are Flash
// pushes, and the per-soldier result cards are retained on slot OBJECTS no widget walk can see.
// TWO STOPS in the screen's own order: the card (name, narrative, reward, faction) followed in the
// same stop by the RESULTS cards one node each, then CONTINUE — the button's retained label over
// the screen's own Enter.

constexpr const char* kCovertReportReaderClass = "X2AccessCovertActionReader";

// Keyed on the screen and discriminated on the action: nothing on this screen respawns, and the
// payload is fixed for the screen's life (BuildScreen runs once, in OnInit).
WireCache gCovertReportWords(kCovertReportReaderClass, "DescribeCovertActionReport");

const std::vector<WireRecord>& FetchCovertReportWords(const GameUI::CovertReportView& view)
{
    return gCovertReportWords.Get({view.screen}, view.actionId);
}

std::unique_ptr<GraphRender> BuildCovertReport()
{
    const GameUI::CovertReportView view = GameUI::ReadCovertReport(gScreen);
    const std::vector<WireRecord>& words = FetchCovertReportWords(view);
    const WireRecord* screenRec = FindRecord(words, "screen");
    const WireRecord* card = FindRecord(words, "card");
    const WireRecord* faction = FindRecord(words, "faction");
    std::vector<const WireRecord*> slots;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "slot")
            slots.push_back(&rec);
    }

    GraphBuilder b;

    b.BeginStop("report");
    b.PushContext("", "", /*positions*/ false);
    int added = 0;
    auto say = [&](const std::string& id, const std::string& text) {
        if (text.empty())
            return;
        b.AddLabel(ControlId::Structural("covertreport/" + id), [text]() { return text; });
        added++;
    };
    if (card) {
        say("name", RecField(*card, "name"));
        say("narrative", RecField(*card, "narrative"));
        say("reward", JoinParts(*card, {"rewardlabel", "reward", "rewarddetails"}));
    }
    if (faction)
        say("faction", JoinParts(*faction, {"title", "name"}));
    // Recognised the screen and the companion answered nothing at all — said for ReportNoText's
    // reason, since Continue still has to be pressed to leave.
    if (added == 0 && slots.empty())
        say("empty", Vocab::CovertReportNoText);
    b.PopContext();

    // The RESULTS cards: one node per slot the container built, under the game's own heading.
    // Each carries the whole card as parts — a card is one thing with one name, which is the
    // case a flat readout loses nothing on. ⛔ In the SAME stop as the title, reward and faction,
    // straight after them: on a stop of their own the results (XP, cohesion, the stat gains,
    // the promotion) were reachable only through RB, and Down from the faction line hit the
    // stop's end - the outcome of the whole action read as missing.
    if (!slots.empty()) {
        b.PushContext(screenRec ? RecField(*screenRec, "slotsheader") : std::string(), "",
            /*positions*/ true);
        for (const WireRecord* rec : slots) {
            NodeVtable vt;
            vt.Type = &TextType();
            std::string label = RecField(*rec, "label");
            if (label.empty())
                label = Vocab::CovertReportCardFallback;
            vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            // The promotion badge — the "!" a sighted player reads off the card.
            const std::string promote = RecField(*rec, "promote");
            if (!promote.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(promote));
                vt.Announcements.back().Kind = kKindAttention;
            }
            // The four value lines in the card's own order: XP, cohesion, the slot reward, and
            // last the risks that fired (or SOLDIER KILLED) — the card draws that one red; the
            // words say what it is.
            for (const char* key : {"value1", "value2", "value3", "value4"}) {
                const std::string value = RecField(*rec, key);
                if (value.empty())
                    continue;
                vt.Announcements.emplace_back(NodeAnnouncement::Static(value));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            b.AddItem(ControlId::Structural("covertreport/slot/" + RecField(*rec, "index")),
                std::move(vt));
        }
        b.PopContext();
    }

    b.BeginStop("actions");
    NodeVtable vt;
    vt.Type = &ButtonType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(
        view.continueLabel.empty() ? std::string(Vocab::ReportContinue()) : view.continueLabel));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    // The screen's own input path: OnUnrealCommand answers Enter with OnContinueClicked, which
    // closes, raises the reward popups and deletes the action. Click() on the button reaches the
    // same handler; the key is what a sighted player presses.
    vt.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEnter); };
    b.AddItem(ControlId::Structural("covertreport/continue"), std::move(vt));

    return b.Build();
}

std::string CovertReportName()
{
    const GameUI::CovertReportView view = GameUI::ReadCovertReport(gScreen);
    const std::vector<WireRecord>& words = FetchCovertReportWords(view);
    const WireRecord* screenRec = FindRecord(words, "screen");
    const WireRecord* card = FindRecord(words, "card");
    std::string name = screenRec ? RecField(*screenRec, "header") : std::string();
    AppendPhrase(name, card ? RecField(*card, "name") : std::string());
    return name.empty() ? std::string(Vocab::ScreenCovertReportFallback) : name;
}

// ---- resistance orders (UIStrategyPolicy) ----
//
// The card board: three faction columns of order SLOTS plus a wild-card column, the HAND of
// unplayed orders along the bottom, and Continue. This recipe is not narration over something
// that works — vanilla's keyboard has exactly one verb here (Escape and Enter both reach
// OnClickedContinue) and placing a card is drag-and-drop through the card's own mouse handler, so
// a blind player could previously read nothing and change nothing. See game_ui.h and the
// companion for the two gates that had to be reproduced.
//
// THE BOARD IS ITS OWN GEOMETRY, and menu mode already speaks it: one ROW per column, its items
// being that column's slots, all sharing a row key. So Left/Right walks one faction's slots and
// Up/Down steps between factions keeping your slot position — which is the comparison a player
// actually makes. The faction's name and influence are a PushContext around each row, announced
// once when focus enters it rather than repeated on every card.
//
// ⛔ THE PICK-UP IS A TWO-STEP GESTURE AND THE HELD CARD IS SAID, NOT SELECTED. Enter picks a card
// up, Enter on a second card puts it down (play / swap / return to hand — the game's own
// SelectCard decides which). The held state rides as an ordinary Value part rather than
// AnnouncementKinds::Selected, deliberately: Selected also makes a node its stop's LANDING node,
// which would silently reroute Tab past every card declared before it.

constexpr const char* kPolicyReaderClass = "X2AccessPolicyReader";

// Keyed on the card pointers plus the screen, and on the HELD card as the extra. RefreshAllDecks
// respawns every card whenever anything moves, so the pointer set covers placement — but picking
// a card UP moves no card at all, and the readout has to change the instant it happens.
WireCache gPolicyWords(kPolicyReaderClass, "DescribePolicy");

const std::vector<WireRecord>& FetchPolicyWords(const GameUI::StrategyPolicyView& view)
{
    std::vector<void*> key;
    key.reserve(view.handCards.size() + 8);
    for (const GameUI::PolicyColumn& col : view.columns) {
        for (const GameUI::PolicyCard& card : col.cards)
            key.push_back(card.handle);
    }
    for (const GameUI::PolicyCard& card : view.handCards)
        key.push_back(card.handle);
    key.push_back(view.screen);
    return gPolicyWords.Get(std::move(key), view.inspectingId);
}

// The verbs are addressed by the GAME's own (column, slot): column -1 is the hand, and the slot
// is the card's index in whichever list holds it. Both halves resolve that pair through the
// screen's own lists, which is what keeps them from ever disagreeing about which card is meant.
void CallPolicyVerb(const char* funcName, int column, int slot)
{
    struct {
        int32_t Column;
        int32_t Slot;
    } params{column, slot};
    if (!GameUI::CallCompanion(kPolicyReaderClass, funcName, &params, nullptr))
        return;
    // Every one of these rebuilds the board (RefreshAllDecks) or moves the held card, and a
    // respawn can land on the freed addresses of the cards it replaced.
    gPolicyWords.Invalidate();
}

const WireRecord* FindPolicyCard(const std::vector<WireRecord>& words, int column, int slot)
{
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "card")
            continue;
        if (atoi(RecField(rec, "column").c_str()) == column
            && atoi(RecField(rec, "slot").c_str()) == slot)
            return &rec;
    }
    return nullptr;
}

const WireRecord* FindPolicyColumn(const std::vector<WireRecord>& words, int index)
{
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "column"
            && atoi(RecField(rec, "index").c_str()) == index)
            return &rec;
    }
    return nullptr;
}

// Backspace while a card is held: put it back where it was. The game's controller build has this
// on B/Escape (UIStrategyPolicy.uc:1253); mouse+keyboard vanilla has NO way out of a pick-up at
// all — the mouse abandons a drag by releasing over nothing, and a two-step selection has no
// equivalent gesture unless we give it one. Installed on EVERY node while holding, in place of
// the remove verb, so "Backspace takes it back" is one rule whatever is focused. Spoken here
// because the rebuild only re-announces the FOCUSED node, and the change (the held marker, the
// drop targets) is usually on other nodes.
void PolicyCancelHold()
{
    Narrator::Say(Narrator::Channel::Focus, Vocab::PolicyPutBack);
    CallPolicyVerb("ClearPolicySelection", 0, 0);
}

// Where a card sits on a LIVE read of the board, by (column, slot) or by its order's ObjectID.
const GameUI::PolicyCard* FindLivePolicyCard(const GameUI::StrategyPolicyView& v, int column,
    int slot)
{
    if (column < 0) {
        for (const GameUI::PolicyCard& c : v.handCards)
            if (c.slot == slot)
                return &c;
        return nullptr;
    }
    for (const GameUI::PolicyColumn& col : v.columns) {
        if (col.index != column)
            continue;
        for (const GameUI::PolicyCard& c : col.cards)
            if (c.slot == slot)
                return &c;
    }
    return nullptr;
}

const GameUI::PolicyCard* FindLivePolicyCardById(const GameUI::StrategyPolicyView& v, int cardId)
{
    if (cardId == 0)
        return nullptr;
    for (const GameUI::PolicyColumn& col : v.columns)
        for (const GameUI::PolicyCard& c : col.cards)
            if (c.cardId == cardId)
                return &c;
    for (const GameUI::PolicyCard& c : v.handCards)
        if (c.cardId == cardId)
            return &c;
    return nullptr;
}

const GameUI::PolicyCard* FindHeldPolicyCard(const GameUI::StrategyPolicyView& v)
{
    for (const GameUI::PolicyColumn& col : v.columns)
        for (const GameUI::PolicyCard& c : col.cards)
            if (c.inspecting)
                return &c;
    for (const GameUI::PolicyCard& c : v.handCards)
        if (c.inspecting)
            return &c;
    return nullptr;
}

// "Placed: Vulture, REAPERS, slot 2" - the order's name, the column's own label, the slot as the
// column draws it (1-based).
std::string PolicyPlacedLine(const std::vector<WireRecord>& words, const std::string& name,
    int column, int slot)
{
    std::string line = Vocab::Format(Vocab::PolicyPlaced, name);
    const WireRecord* colRec = FindPolicyColumn(words, column);
    if (colRec)
        AppendPhrase(line, RecField(*colRec, "label"));
    AppendPhrase(line, Vocab::Format(Vocab::PolicySlotNumber, std::to_string(slot + 1)));
    return line;
}

// Enter on a card: pick it up, or put the held one down. Everything is decided on a LIVE read at
// the press, never from the render's closure - the board changes under a held card without a
// single card pointer changing, so a render built before the pick-up could still think nothing
// was held and refuse a blank slot with "nothing to pick up" while the game would have placed the
// card there. After the verb the board is read again and the outcome said: the game answers a
// pick-up with nothing and a drop with a card sound, and the rebuild re-reads only the focused
// node, which is usually not the card that moved.
void PolicySelectCard(int column, int slot)
{
    const GameUI::StrategyPolicyView live = GameUI::ReadStrategyPolicy(gScreen);
    const GameUI::PolicyCard* target = FindLivePolicyCard(live, column, slot);
    const std::vector<WireRecord> words = FetchPolicyWords(live);
    const bool holding = live.inspectingId != 0;
    const WireRecord* targetRec = FindPolicyCard(words, column, slot);
    const std::string targetName = targetRec ? RecField(*targetRec, "name") : std::string();
    const std::string drop = (holding && targetRec) ? RecField(*targetRec, "drop") : std::string();

    // The held card before the press: where it was and what it is called.
    const GameUI::PolicyCard* heldCard = FindHeldPolicyCard(live);
    const int heldId = live.inspectingId;
    const int heldColumn = heldCard ? heldCard->column : -2;
    const int heldSlot = heldCard ? heldCard->slot : -1;
    const WireRecord* heldRec = heldCard ? FindPolicyCard(words, heldColumn, heldSlot) : nullptr;
    const std::string heldName = heldRec ? RecField(*heldRec, "name") : std::string();

    // The refusals the game makes SILENTLY, captioned at the keypress. drop == "0" is
    // SelectCard's wordless negative click; empty hands on a blank or locked slot (cardId 0) or
    // a vital card is CanDragCard() refusing without a sound at all. ⛔ The verb is still sent
    // in every case - the game stays the authority on what happens, the caption only covers its
    // silence, and the read-only calendar gate keeps its own voice (UICantChangeOrders through
    // the popup recipe, announced once on the screen name).
    const Vocab::Word* refusal = nullptr;
    if (holding) {
        if (drop == "0")
            refusal = &Vocab::PolicyCantPlace;
    } else if (live.canPlay && target) {
        if (target->cardId == 0)
            refusal = &Vocab::PolicyCantPick;
        else if (target->vital)
            refusal = &Vocab::PolicyCantMove;
    }
    if (refusal)
        Narrator::Say(Narrator::Channel::Focus, std::string(*refusal));
    CallPolicyVerb("SelectPolicyCard", column, slot);
    if (refusal || !live.canPlay)
        return;

    const GameUI::StrategyPolicyView after = GameUI::ReadStrategyPolicy(gScreen);
    const int heldAfter = after.inspectingId;
    if (!holding) {
        if (heldAfter != 0 && !targetName.empty())
            Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::PolicyPickedUp, targetName));
        return;
    }
    if (heldAfter == heldId) {
        // Nothing moved and nothing was predicted to refuse: the game's own silent no.
        Narrator::Say(Narrator::Channel::Focus, Vocab::PolicyCantPlace);
        return;
    }
    if (heldAfter != 0) {
        // Another hand card taken up in place of the first (SelectCard's hand-to-hand branch).
        if (!targetName.empty())
            Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::PolicyPickedUp, targetName));
        return;
    }
    if (heldName.empty())
        return;
    if (column == heldColumn && slot == heldSlot) {
        Narrator::Say(Narrator::Channel::Focus, Vocab::PolicyPutBack); // Enter on the held card itself puts it down
        return;
    }
    const GameUI::PolicyCard* landed = FindLivePolicyCardById(after, heldId);
    // A slotted card held and a HAND card pressed: in controller mode the game plays the hand
    // card into the held card's slot and the held card goes back to the hand
    // (UIStrategyPolicy.SelectCard, the controller branch of the slot-held, hand-target case);
    // with the mouse only the held card returns. Say the hand card's move first when it made one.
    if (column < 0 && heldColumn >= 0 && target && target->cardId != 0) {
        const GameUI::PolicyCard* played = FindLivePolicyCardById(after, target->cardId);
        if (played && played->column >= 0 && !targetName.empty())
            Narrator::Say(Narrator::Channel::Focus, PolicyPlacedLine(words, targetName, played->column, played->slot));
    }
    if (landed && heldColumn >= 0 && landed->column == heldColumn && landed->slot == heldSlot) {
        // Still where it was: the hold was only cleared (a controller-mode hand press the game
        // refused to play), so nothing moved.
        Narrator::Say(Narrator::Channel::Focus, Vocab::PolicyPutBack);
    } else if (landed && landed->column < 0) {
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::PolicyReturnedToHand, heldName));
    } else if (landed) {
        Narrator::Say(Narrator::Channel::Focus, PolicyPlacedLine(words, heldName, landed->column, landed->slot));
    } else if (column >= 0) {
        // The board was not readable yet; the drop target is where a play or swap lands it.
        Narrator::Say(Narrator::Channel::Focus, PolicyPlacedLine(words, heldName, column, slot));
    } else if (heldColumn >= 0) {
        // A hand card was pressed: every branch of SelectCard for that case sends the held
        // slotted card back to the hand.
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::PolicyReturnedToHand, heldName));
    }
    // A slotted card pressed with another card held: the held card took its slot and the card
    // that was there moved — back to the hand, or into the held card's old slot on a swap. The
    // game does it with no word (live: Guardian Angels vanished into the hand), so say where it
    // went, after the Placed line that explains why.
    if (column >= 0 && target && target->cardId != 0 && target->cardId != heldId
        && !targetName.empty()) {
        const GameUI::PolicyCard* displaced = FindLivePolicyCardById(after, target->cardId);
        if (displaced && displaced->column < 0)
            Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::PolicyReturnedToHand, targetName));
        else if (displaced && (displaced->column != column || displaced->slot != slot))
            Narrator::Say(Narrator::Channel::Focus, PolicyPlacedLine(words, targetName, displaced->column, displaced->slot));
    }
}

// Backspace on a slotted card: take it back out. Said when the slot no longer holds it.
void PolicyRemoveCard(int column, int slot)
{
    const GameUI::StrategyPolicyView live = GameUI::ReadStrategyPolicy(gScreen);
    const GameUI::PolicyCard* target = FindLivePolicyCard(live, column, slot);
    const int cardId = target ? target->cardId : 0;
    const std::vector<WireRecord> words = FetchPolicyWords(live);
    const WireRecord* rec = FindPolicyCard(words, column, slot);
    const std::string name = rec ? RecField(*rec, "name") : std::string();
    CallPolicyVerb("RemovePolicyCard", column, slot);
    if (cardId == 0 || name.empty())
        return;
    const GameUI::StrategyPolicyView after = GameUI::ReadStrategyPolicy(gScreen);
    const GameUI::PolicyCard* now = FindLivePolicyCard(after, column, slot);
    if (!now || now->cardId != cardId)
        Narrator::Say(Narrator::Channel::Focus, Vocab::Format(Vocab::PolicyRemoved, name));
}

// One card, whether it is an order, a locked slot or an empty one. The three read completely
// differently and only the first has a name at all.
NodeVtable PolicyCardNode(const GameUI::PolicyCard& card, const WireRecord* rec,
    const std::string& removeLabel, bool canPlay, bool holding)
{
    const std::string name = rec ? RecField(*rec, "name") : std::string();
    const std::string hint = rec ? RecField(*rec, "hint") : std::string();

    NodeVtable vt;
    vt.Type = &ButtonType();
    // A locked slot has only its influence hint; an empty one may have nothing at all, and it is
    // the thing a player is aiming at — so it is NAMED rather than skipped.
    std::string label = name;
    if (label.empty())
        label = hint;
    if (label.empty())
        label = Vocab::PolicyEmptySlot;
    vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;

    if (!name.empty()) {
        // What the order actually DOES — the one fact that decides where a card goes. The quote
        // is deliberately not here: it is flavour, and speech is serial. It rides on Space.
        const std::string summary = RecField(*rec, "summary");
        if (!summary.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(summary));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        if (!hint.empty()) {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(hint));
            vt.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        if (RecField(*rec, "attention") == "1") {
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Attention));
            vt.Announcements.back().Kind = kKindAttention;
        }
        const std::string quote = RecField(*rec, "quote");
        if (!quote.empty())
            vt.OnTooltip = [quote]() { Narrator::Say(Narrator::Channel::Aid, quote); };
    }

    // ⛔ A plain Value part, NOT AnnouncementKinds::Selected — see the section header.
    if (card.inspecting) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::PolicyHeld));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
    }

    // The companion's drop prediction (`drop=`, board cards only, only while holding): "1" is a
    // slot the game would accept the held card into — said, because the game SHOWS its legal
    // drop spots while a drag is live and a two-step selection has nothing to see.
    const std::string drop
        = (holding && rec) ? RecField(*rec, "drop") : std::string();
    if (drop == "1") {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::PolicyDropTarget));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
    }

    const int column = card.column;
    const int slot = card.slot;
    // Refusal captions and the outcome line are decided at the press on a live read
    // (PolicySelectCard), not from this render.
    vt.OnActivate = [column, slot]() { PolicySelectCard(column, slot); };

    if (holding) {
        // While holding, Backspace means "put it back" everywhere — see PolicyCancelHold.
        vt.OnSecondary = []() { PolicyCancelHold(); };
    } else if (canPlay && column >= 0 && !card.locked && !card.vital && card.cardId != 0
        && (!rec || RecField(*rec, "removable") != "0")) {
        // Backspace takes a card back out of a slot — vanilla's FXS_BUTTON_X, a gamepad button.
        // Only where the game would allow it: a hand card has nowhere to go back to, and a vital
        // order (MarkCardAsSpecial) cannot be removed at all.
        vt.Announcements.emplace_back(NodeAnnouncement::Static(removeLabel));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
        vt.OnSecondary = [column, slot]() { PolicyRemoveCard(column, slot); };
    }
    return vt;
}

std::unique_ptr<GraphRender> BuildStrategyPolicy()
{
    const GameUI::StrategyPolicyView view = GameUI::ReadStrategyPolicy(gScreen);
    const std::vector<WireRecord>& words = FetchPolicyWords(view);
    const WireRecord* screenRec = FindRecord(words, "screen");
    const std::string removeLabel
        = screenRec ? RecField(*screenRec, "removelabel") : std::string();

    GraphBuilder b;
    ControlId start;
    const bool holding = view.inspectingId != 0;

    b.BeginStop("board");
    for (const GameUI::PolicyColumn& col : view.columns) {
        if (col.cards.empty())
            continue;
        const WireRecord* colRec = FindPolicyColumn(words, col.index);
        // The faction's name and its influence, announced once on entering the row rather than
        // repeated on every card in it. An unmet faction reads as the game's own
        // "UNKNOWN FACTION" — that withholding is the screen's, not ours.
        if (colRec)
            b.PushContext(JoinParts(*colRec, {"label", "influence"}), "", /*positions*/ true);

        // One row per column, all sharing a key, so Up/Down keeps the slot position while
        // stepping between factions — the comparison this board exists for.
        b.StartRow("policy/board");
        for (const GameUI::PolicyCard& card : col.cards) {
            ControlId id = ControlId::Referenced(card.handle,
                "policy/" + std::to_string(col.index) + "/" + std::to_string(card.slot));
            gFocus[id.StructuralKey] = FocusTarget{-1, card.handle, false, nullptr};
            if (!start.IsValid())
                start = id;
            b.AddItem(std::move(id),
                PolicyCardNode(card, FindPolicyCard(words, col.index, card.slot), removeLabel,
                    view.canPlay, holding));
        }
        b.EndRow();

        if (colRec)
            b.PopContext();
    }

    if (!view.handCards.empty()) {
        b.BeginStop("hand");
        // DeckTitle names the HAND ("AVAILABLE ORDERS:"), not the screen — which is why the
        // screen name below is one of ours.
        const std::string deck
            = screenRec ? RecField(*screenRec, "decktitle") : std::string();
        if (!deck.empty())
            b.PushContext(deck, "", /*positions*/ true);
        b.StartRow("policy/hand");
        for (const GameUI::PolicyCard& card : view.handCards) {
            ControlId id
                = ControlId::Referenced(card.handle, "policy/hand/" + std::to_string(card.slot));
            gFocus[id.StructuralKey] = FocusTarget{-1, card.handle, false, nullptr};
            b.AddItem(std::move(id),
                PolicyCardNode(card, FindPolicyCard(words, -1, card.slot), removeLabel,
                    view.canPlay, holding));
        }
        b.EndRow();
        if (!deck.empty())
            b.PopContext();
    }

    // ⛔ Continue is a real node even though Escape already reaches it. OnClickedContinue is not
    // merely a close — it submits OnCardScreenConfirm and, with orders still unplayed, raises the
    // "you have orders left" dialog. A player who has just been told the board is read-only needs
    // a way OUT that is a control rather than a key they have to know.
    b.BeginStop("continue");
    {
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(
            screenRec ? RecField(*screenRec, "continue") : std::string(Vocab::PopupContinue())));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = []() { CallPolicyVerb("ContinuePolicy", 0, 0); };
        // "Backspace puts the held card back" holds on this node too — one rule, whatever is
        // focused when the player changes their mind.
        if (holding)
            vt.OnSecondary = []() { PolicyCancelHold(); };
        b.AddItem(ControlId::Structural("policy/continue"), std::move(vt));
    }

    if (start.IsValid())
        b.SetStart(start);
    return b.Build();
}

void* ProbeStrategyPolicy()
{
    return GameUI::FindStrategyPolicyScreen();
}

std::string StrategyPolicyName()
{
    const GameUI::StrategyPolicyView view = GameUI::ReadStrategyPolicy(gScreen);
    std::string name = Vocab::ScreenPolicy();
    // Said here and nowhere else: outside the monthly report every card refuses, and repeating
    // that on a dozen cards would be noise where saying it once, on arrival, is the whole answer.
    if (!view.canPlay)
        AppendPhrase(name, Vocab::PolicyReadOnly);
    return name;
}

} // namespace

// ---- what the navigator calls back into this file for ----
//
// Detach() has to hand the tray icon we hovered its matching MOUSE_OUT, so this one function is
// outside the anonymous namespace above; it is declared in recipe_context.h and is the only
// symbol any recipe TU exports besides its Recipe objects. gGeoHovered stays file-local — a
// function in the enclosing namespace still sees the anonymous namespace's names.

void ClearGeoscapeHover()
{
    if (!gGeoHovered)
        return;
    void* screen = GameUI::FindStrategyMapScreen();
    if (screen) {
        GameUI::StrategyMapView live = GameUI::ReadStrategyMap(screen);
        for (const GameUI::TrayIcon& icon : live.icons) {
            if (icon.handle == gGeoHovered) {
                GameUI::MoveTrayHover(icon, /*entering*/ false);
                break;
            }
        }
    }
    gGeoHovered = nullptr;
}

// Polled from the navigator's tick, beside WatchPendingResearch and for the same reason: CONFIRM
// ACTION raises the confirm alert ON the stack above the covert-actions screen, so the outcome is
// judged only once that screen INSTANCE has left the stack (accepting the alert closes it) and
// only if the action is then running. A cancelled alert leaves the screen up and never speaks.
// Every exit is logged, so a live miss names its branch.
void WatchPendingCovertLaunch()
{
    if (!gPendingCovertLaunch.active)
        return;
    if (CovertClock::now() - gPendingCovertLaunch.start > kCovertPendingWindow) {
        LOG_INFO("MenuNavigator: pending covert launch timed out unanswered");
        gPendingCovertLaunch = {};
        return;
    }
    // A blank walk says nothing about any screen: hold.
    if (!GameUI::StackReadable())
        return;
    // The covert screen still there (the alert is open over it, or was cancelled back to it), or
    // a popup on top (the confirm alert itself, or whatever came up in its place) - still pending.
    if ((gPendingCovertLaunch.screen && GameUI::IsScreenOnStack(gPendingCovertLaunch.screen))
        || GameUI::FindPopupScreen().screen) {
        gPendingCovertLaunch.goneSince = {};
        return;
    }
    const CovertClock::time_point now = CovertClock::now();
    if (gPendingCovertLaunch.goneSince == CovertClock::time_point{}) {
        gPendingCovertLaunch.goneSince = now;
        return;
    }
    if (now - gPendingCovertLaunch.goneSince < kCovertGoneSettle)
        return;
    gPendingCovertLaunch = {};
    const std::vector<WireRecord> recs
        = FetchCompanionRecords(kCovertActionReaderClass, "DescribeCovertLaunch");
    const WireRecord* rec = FindRecord(recs, "started");
    const std::string name = rec ? RecField(*rec, "name") : std::string();
    if (name.empty()) {
        LOG_INFO("MenuNavigator: covert actions left without the action starting");
        return;
    }
    std::string line = Vocab::Format(Vocab::CovertActionStarted, name);
    AppendPhrase(line, JoinParts(*rec, {"durlabel", "duration"}));
    Narrator::Say(Narrator::Channel::Focus, line);
    LOG_INFO("MenuNavigator: covert action started: %s", name.c_str());
}

// ---- the recipes this file defines ----
//
// ⛔ THE PROBE ORDER IS NOT HERE. It is the `kRecipes` array literal in menu_navigator.cpp,
// the one place that lists every recipe in a single readable sequence next to the loop that
// consumes it. Adding a recipe means adding it there as well as declaring it in recipes.h; a
// recipe declared and never listed is a screen that is silently never probed. Each definition
// below keeps the sentence that argues where in that order it belongs.

const Recipe kEndGameRecipe{
    "campaign result", ProbeFocused<GameUI::FindEndGameStatsScreen>, BuildEndGame, EndGameName};

// The card stacks over UIPersonnel_BarMemorial, so it must probe before the roster.
const Recipe kMemorialDetailsRecipe{"memorial details",
    ProbeFocused<GameUI::FindMemorialDetailsScreen>, BuildMemorialDetails, MemorialDetailsName};

void SquadSelectPadTrigger(bool right)
{
    SquadSelectPadButton(right ? GameUI::kCmdTriggerRight : GameUI::kCmdTriggerLeft);
}

const Recipe kSquadSelectRecipe{
    "squad select", ProbeFocused<GameUI::FindSquadSelect>, BuildSquadSelect, SquadSelectName};

// Squad select's post-mission twin, and like it listed below everything it can push — the
// promotion screens, the bond screen, the photobooth, dialogs and popups all resolve first.
const Recipe kAfterActionRecipe{
    "after action", ProbeFocused<GameUI::FindAfterAction>, BuildAfterAction, AfterActionName};

const Recipe kArmoryLoadoutRecipe{
    "armory loadout", ProbeFocused<GameUI::FindArmoryLoadout>, BuildArmoryLoadout,
    ArmoryLoadoutName};

// The hub: UNDER every screen it opens — the loadout, the promotion screens, the bond screen,
// the implant and weapon-upgrade lists, the photobooth, its dismiss dialog — and over the Armory
// room. Its probe insists on focus, which is what stands it down under all of them.
const Recipe kArmoryMenuRecipe{"armory", ProbeFocused<GameUI::FindArmoryMenuScreen>,
    BuildArmoryMenu, ArmoryMenuName, SetArmoryMenuListIndex};

// Weapon upgrades and the pattern picker: one recipe, since the picker is a subclass pushed over
// the upgrade screen and the finder takes the topmost of the family. Over the hub; under the
// rename dialog (the text-entry observer's, a real screen) and the confirm dialog. No
// SetListIndex: THREE lists, each written back through its own FocusTarget.
// Soldier customization: pushed over the armory hub or the character pool, the picker over any
// screen of its own family (the probe resolves that itself), raising only the text-entry dialog
// and dialogs. The colour selector is a child of the screen, not a stack entry.
const Recipe kCustomizeRecipe{"customize", ProbeFocused<GameUI::FindCustomizeScreen>,
    BuildCustomize, CustomizeName, SetCustomizeListIndex};
// The strip-equipment menu: over the loadout and over squad select, under its own confirmations.
const Recipe kManageEquipmentRecipe{"manage equipment",
    ProbeFocused<GameUI::FindManageEquipmentScreen>, BuildManageEquipment, ManageEquipmentName,
    SetManageEquipmentListIndex};
const Recipe kWeaponUpgradeRecipe{"weapon upgrades",
    ProbeFocused<GameUI::FindWeaponUpgradeScreen>, BuildWeaponUpgrade, WeaponUpgradeName};

// Above the ant farm and the Avenger HUD it sits over, below anything it pushes (a mission
// briefing, the pause menu, a dialog) — which is what ProbeGeoscape's "must be the current
// screen" test enforces, mirroring UIStrategyMap's own input routing.
const Recipe kGeoscapeRecipe{"geoscape tray", ProbeGeoscape, BuildGeoscape, GeoscapeName};

const Recipe kPopupRecipe{"popup", ProbePopup, BuildPopup, PopupName};

// Below the modals (a dialog, an alert, the sitrep detail popup all push OVER a blade and must
// win while they are up) and above the geoscape tray the blade covers. The blade's probe insists
// on being the topmost stack screen, which enforces the same thing from its own side.
const Recipe kMissionBladeRecipe{
    "mission blade", ProbeFocused<GameUI::FindMissionBladeScreen>, BuildMissionBlade,
    MissionBladeName, GameUI::SetMissionIntelIndex};

// The blade's sequel: pushed over the geoscape when the Skyranger's flight ends, and under only
// the modals — its probe insists on being the focused stack screen, so it stands down under a
// dialog and under the recall narrative's own screens.
const Recipe kSkyrangerArrivesRecipe{"skyranger arrives",
    ProbeFocused<GameUI::FindSkyrangerArrivesScreen>, BuildSkyrangerArrives,
    SkyrangerArrivesName};

// Above the Resistance Ring it is pushed over (the room recipe) and above the personnel roster's
// family only in the sense that it can never be topmost at the same time — UIPersonnel_CovertAction
// is PUSHED ON TOP of this screen when a slot asks for a soldier, so the roster must win while it
// is up. ProbeCovertActions insists on being the current screen, which settles both: it stands
// down under the picker, under the confirm popup, and under the armory the EDIT verb opens.
const Recipe kCovertActionsRecipe{"covert actions", ProbeCovertActions, BuildCovertActions,
    CovertActionsName, SetCovertActionListIndex};

// The result screen: pushed over the geoscape by the action-complete sequence, and above it only
// the reward popups its Continue raises, which resolve earlier. Never on the stack with the picker.
// No SetListIndex: no UIList, and the one button is navigable on its own.
const Recipe kCovertReportRecipe{"covert report", ProbeFocused<GameUI::FindCovertReportScreen>,
    BuildCovertReport, CovertReportName};

// No SetListIndex: the board is FIVE lists (four columns and the hand), and Recipe's hook takes
// one index against one screen. Focus write-back goes through FocusTarget::button instead —
// UIStrategyPolicy_Card is a navigable UIPanel, and the screen's own navigator is live on
// mouse+keyboard (DisableNavigation is called only under `ISCONTROLLERACTIVE).
const Recipe kStrategyPolicyRecipe{
    "resistance orders", ProbeStrategyPolicy, BuildStrategyPolicy, StrategyPolicyName};

// ---- promotion recipe (UIArmory_Promotion, UIArmory_PromotionHero, UIArmory_PromotionPsiOp) ----
//
// THE TREE IS A TABLE, so it is emitted as one — ranks down, branches across, which is the
// GraphSheet case more squarely than the personnel roster was. Column 0 is the RANK and carries
// the whole row as extra parts, so arrowing down reads the tree the way a flat list would;
// stepping Right lands on one ability at a time under its branch heading; Up/Down then reads
// ONE BRANCH down the ranks, which is the question a player actually asks ("what does the
// Shadow path give me?") and the one no flattened list can answer.
//
// ⛔ THIS ORIENTATION IS A TRANSPOSE OF THE HERO SCREEN, which draws ranks as COLUMNS. Taken
// deliberately: rank is the ordinal spine on both screens, so Up/Down means "later" in both, and
// the classic and hero trees then speak identically. The sheet hands us the other axis for free,
// so nothing is lost by choosing.
//
// ⛔ THE HERO SCREEN HAS NO KEYBOARD AT ALL (see the note over ReadPromotion), so this recipe is
// not a reading aid there — it is the only way in. That also means focus write-back is not a
// nicety: SetPromotionSelection drives the screen's own cursor and calls PreviewAbility, so the
// description panel repaints and a sighted person can follow what the player is hearing.
//
// ⚠ DO NOT "RESTORE" TAB HERE. UIArmory_Promotion.OnUnrealCommand declares FXS_KEY_TAB TWICE:
// once inside `if(`notdefined(FINAL_RELEASE))` where it calls RankUpSoldier outright, and again
// below it for soldier cycling. The first label wins, and retail is NOT a FINAL_RELEASE build —
// that is the same fact the dev harness leans on for the cheat manager (`obj list
// class=XComTacticalCheatManager` answers in a live retail mission). So the layer's Tab claim
// (next stop) is standing between the player and a free promotion, and giving Tab back to the
// screen to recover soldier cycling would hand it to them. Unverified live; check before acting.
constexpr const char* kPromotionReaderClass = "X2AccessPromotionReader";

// Keyed on the row widgets plus the screen, exactly like the roster's. The SELECTION is not part
// of the key: nothing here is the selection's shadow — the description panel is the game's own
// repaint, not something we read — so re-asking on every arrow press would walk the whole tree
// through the template manager once per keystroke for no new words.
//
// ⛔ A WireCache, so Detach() drops it. The first version kept its own record vector, and the
// purchase asks a confirm dialog: the dialog detaches this recipe, the buy rewrites the rows IN
// PLACE (UIArmory_Promotion.PopulateData reuses its list items and only spawns them when missing,
// so the row pointers in the key do not change), and the recipe came back to the old words —
// "promotion available, Blood Trail, available" about an ability the soldier had just learned.
// `extra` folds in each row's eligible and disabled bits and each icon's visibility, the flags
// the buy flips on the very same widgets, so a purchase that never detached (the hero screen)
// still re-asks.
WireCache gPromotionWords(kPromotionReaderClass, "DescribePromotion");

const std::vector<WireRecord>& FetchPromotionWords(const GameUI::PromotionView& view)
{
    long long signature = 0;
    for (const GameUI::PromotionRow& row : view.rows) {
        signature = signature * 31 + (row.eligible ? 1 : 0) + (row.disabled ? 2 : 0);
        for (const GameUI::PromotionCell& cell : row.cells)
            signature = signature * 31 + (cell.visible ? 1 : 0);
    }
    // The soldier is part of the key: CycleToSoldier rebuilds the same screen over the same row
    // widgets, so the pointers and flags alone can match another soldier's tree.
    signature = signature * 31 + view.unitId;
    return FetchWordsKeyedOnRows(gPromotionWords, view.screen, view.rows, signature);
}

// The companion addresses every cell by (rank, branch) rather than by position, so a slot the
// tree does not fill is simply absent and the ones after it keep their branch numbers.
const WireRecord* FindPromotionCell(const std::vector<WireRecord>& records, int rank, int branch)
{
    for (const WireRecord& rec : records) {
        if (RecField(rec, "kind") == "cell" && atoi(RecField(rec, "rank").c_str()) == rank
            && atoi(RecField(rec, "branch").c_str()) == branch)
            return &rec;
    }
    return nullptr;
}

const WireRecord* FindPromotionRowRec(const std::vector<WireRecord>& records, int rank)
{
    for (const WireRecord& rec : records) {
        if (RecField(rec, "kind") == "row" && atoi(RecField(rec, "rank").c_str()) == rank)
            return &rec;
    }
    return nullptr;
}

// Our own word for a state the screen carries as ICON COLOUR alone. "available" and
// "unaffordable" are BOTH eUIPromotionState_Normal on screen and differ only in the foreground
// colour, which is precisely the channel speech loses.
std::string PromotionStateWord(const std::string& state)
{
    if (state == "owned")
        return Vocab::PromoOwned;
    if (state == "available")
        return Vocab::PromoAvailable;
    if (state == "unaffordable")
        return Vocab::PromoUnaffordable;
    if (state == "prereq")
        return Vocab::PromoPrereq;
    if (state == "spent")
        return Vocab::PromoSpent;
    // A rank waiting behind a LOWER unassigned one (a soldier who arrived already ranked): the
    // screen draws it disabled until the lower pick is made, which is not the same as spent.
    if (state == "later")
        return Vocab::PromoLater;
    return std::string(); // locked — the game's own placeholder title already says so
}

// A row's index in the LIVE view, matched on the game's own rank rather than on our position:
// the handler runs from the input drain a frame or more after the render, and PopulateData
// respawns every widget whenever an ability is bought.
int PromotionRowByRank(const GameUI::PromotionView& view, int rank)
{
    for (size_t i = 0; i < view.rows.size(); i++) {
        if (view.rows[i].rank == rank)
            return static_cast<int>(i);
    }
    return -1;
}

SheetConfig PromotionSheetConfig()
{
    return SheetConfig{Vocab::TableBlank, Vocab::RoleTable, &TextType()};
}

std::unique_ptr<GraphRender> BuildPromotion()
{
    gFocus.clear();

    GameUI::PromotionView view = GameUI::ReadPromotion(gScreen);
    if (!view.valid)
        return nullptr; // InitPromotion has not run PopulateData yet — treated as "closed"

    const std::vector<WireRecord>& words = FetchPromotionWords(view);
    static const WireRecord kEmptyRecord;
    const WireRecord* screenRec = nullptr;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "screen") {
            screenRec = &rec;
            break;
        }
    }
    if (!screenRec)
        screenRec = &kEmptyRecord;

    const std::string apLabel = RecField(*screenRec, "aplabel");

    GraphBuilder b;

    // ---- the lead lines: who this is, and what they have to spend ----
    b.BeginStop("tree");

    {
        // The soldier and their class, which every armory screen draws in the header and which
        // is the context for everything below it.
        std::string line = RecField(*screenRec, "unit");
        AppendPhrase(line, RecField(*screenRec, "class"));
        AppendPhrase(line, RecField(*screenRec, "header"));
        if (!line.empty())
            b.AddLabel(ControlId::Structural("promo/who"), [line]() { return line; });
    }

    // The AP wallet. Hero screens only — the classic rank pick is free, so there is no wallet on
    // screen and inventing one would be information a sighted player does not have.
    if (!RecField(*screenRec, "sharedap").empty()) {
        std::string line = RecField(*screenRec, "sharedlabel");
        AppendPhrase(line, RecField(*screenRec, "sharedap"));
        std::string soldier = RecField(*screenRec, "soldierlabel");
        AppendPhrase(soldier, RecField(*screenRec, "soldierap"));
        AppendPhrase(line, soldier);
        AppendPhrase(line, RecField(*screenRec, "combatintel"));
        b.AddLabel(ControlId::Structural("promo/ap"), [line]() { return line; });
    }

    // ---- the tree ----
    std::vector<std::string> columns;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "cols") {
            columns = RecFieldAll(rec, "col");
            break;
        }
    }

    GraphSheet sheet(b, "promo/", PromotionSheetConfig());
    sheet.Region("", columns);

    ControlId start;
    bool haveStart = false;
    const int rowCount = static_cast<int>(view.rows.size());
    int position = 0;
    int rowIndex = -1;

    for (const GameUI::PromotionRow& row : view.rows) {
        const int rank = row.rank;
        const WireRecord* rowRec = FindPromotionRowRec(words, rank);
        position++;
        rowIndex++;

        NodeVtable primary;
        primary.Type = &ButtonType();
        std::string rankName = rowRec ? RecField(*rowRec, "name") : std::string();
        if (rankName.empty())
            rankName = Vocab::PromoRankFallback;
        primary.Announcements.emplace_back(NodeAnnouncement::Static(rankName));
        primary.Announcements.back().Kind = AnnouncementKinds::Label;

        // The whole-row readout, carried on the PRIMARY as extra parts — this is what keeps the
        // flat reading and the tabular one the same graph.
        std::vector<std::pair<int, NodeVtable>> cells;
        int lockedCells = 0;
        int realCells = 0;
        std::string lockedTitle;
        std::vector<std::string> rowParts;
        std::string rowDescriptions; // what Space says on the row itself, see below

        for (const GameUI::PromotionCell& cell : row.cells) {
            const WireRecord* cellRec = FindPromotionCell(words, rank, cell.branch);
            // A hidden icon and a missing record are the same thing said twice: the tree has no
            // ability at this branch. Left as a GAP so the branches after it keep their numbers.
            if (!cellRec || !cell.visible)
                continue;
            realCells++;

            const std::string name = RecField(*cellRec, "name");
            const std::string state = RecField(*cellRec, "state");
            const std::string stateWord = PromotionStateWord(state);
            const std::string cost = RecField(*cellRec, "cost");
            const std::string desc = RecField(*cellRec, "desc");
            const std::string prereq = RecField(*cellRec, "prereq");
            const std::string exclusive = RecField(*cellRec, "exclusive");
            if (state == "locked") {
                lockedCells++;
                if (lockedTitle.empty())
                    lockedTitle = name;
            }

            NodeVtable vt;
            vt.Type = &ButtonType();
            vt.Announcements.emplace_back(NodeAnnouncement::Static(name));
            vt.Announcements.back().Kind = AnnouncementKinds::Label;
            if (!stateWord.empty()) {
                vt.Announcements.emplace_back(NodeAnnouncement::Static(stateWord));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            if (!cost.empty()) {
                // The game's own label for the unit, so this is not a bare number in a sentence
                // that never says what it counts.
                std::string costLine = cost;
                AppendPhrase(costLine, apLabel);
                vt.Announcements.emplace_back(NodeAnnouncement::Static(costLine));
                vt.Announcements.back().Kind = AnnouncementKinds::Value;
            }
            for (const std::string& warning : {prereq, exclusive}) {
                if (warning.empty())
                    continue;
                vt.Announcements.emplace_back(NodeAnnouncement::Static(warning));
                vt.Announcements.back().Kind = AnnouncementKinds::Reason;
            }

            // Space: the long description. It is the one thing on this screen that would make
            // every arrow press a paragraph, so it stays behind the tooltip key like every other
            // description in the layer.
            if (!desc.empty()) {
                vt.OnTooltip = [desc]() { Narrator::Say(Narrator::Channel::Aid, desc); };
                // A locked rank's placeholder text is not a description, and its name stays
                // unspoken (the existing rule), so only unlocked cells ride the row's Space.
                if (state != "locked") {
                    std::string described = name;
                    AppendPhrase(described, desc);
                    AppendPhrase(rowDescriptions, described);
                }
            }

            const int branch = cell.branch;
            vt.OnActivate = [rank, branch]() {
                GameUI::PromotionView live = GameUI::ReadPromotion(gScreen);
                int r = PromotionRowByRank(live, rank);
                if (r >= 0)
                    GameUI::ActivatePromotionCell(live, r, branch);
                // The verb may buy in place (no confirm dialog on a path the game keeps for
                // itself), and the rebuild right behind this call must not serve the old words.
                gPromotionWords.Invalidate();
            };

            // Each cell's own line in the row summary: the name plus its state, which is what a
            // sighted player takes from the icon at a glance.
            std::string part = name;
            AppendPhrase(part, stateWord);
            rowParts.push_back(part);

            cells.emplace_back(cell.branch + 1, std::move(vt));
        }

        // A rank the soldier has not reached draws the same placeholder in every slot. Saying it
        // once is what the row LOOKS like; saying it four times is an artefact of reading cells.
        if (realCells > 0 && lockedCells == realCells) {
            if (!lockedTitle.empty()) {
                primary.Announcements.emplace_back(NodeAnnouncement::Static(lockedTitle));
                primary.Announcements.back().Kind = AnnouncementKinds::Value;
            }
        } else {
            for (const std::string& part : rowParts) {
                primary.Announcements.emplace_back(NodeAnnouncement::Static(part));
                primary.Announcements.back().Kind = AnnouncementKinds::Value;
            }
        }

        // Space on the ROW itself (where focus lands, and the only node on the classic screen
        // that is not a single cell): the descriptions of the abilities the rank shows, each
        // under its own name. Without it Space on the row was silent and the descriptions were
        // reachable only by stepping into a cell nobody was told to look for.
        if (!rowDescriptions.empty())
            primary.OnTooltip = [rowDescriptions]() { Narrator::Say(Narrator::Channel::Aid, rowDescriptions); };

        // The screen highlights this rank and banners m_strNewRank over it — a whole affordance
        // carried by a colour and a badge.
        if (rowRec && !RecField(*rowRec, "promote").empty()) {
            primary.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::PersonnelPromote));
            primary.Announcements.back().Kind = kKindAttention;
        }

        primary.Announcements.emplace_back(
            NodeAnnouncement::Static(Vocab::Position(position, rowCount)));
        primary.Announcements.back().Kind = AnnouncementKinds::Position;

        sheet.RowAt(std::move(primary), row.handle, std::move(cells));

        // Focus write-back, per cell: landing anywhere in the row must move the GAME's cursor to
        // that exact (rank, branch), because the row's own SelectAbility reads it back.
        for (int col = 0; col <= static_cast<int>(row.cells.size()); col++) {
            const int branch = col == 0 ? 0 : col - 1;
            std::string key = GraphSheet::RowKey("promo/", row.handle, col);
            gFocus[key] = FocusTarget{-1, nullptr, false, [rank, branch]() {
                GameUI::PromotionView live = GameUI::ReadPromotion(gScreen);
                int r = PromotionRowByRank(live, rank);
                if (r >= 0)
                    GameUI::SetPromotionSelection(live, r, branch);
            }};
            if (col == 0 && !haveStart && (rowIndex == view.selectedRow || position == 1)) {
                start = ControlId::Referenced(row.handle, key);
                haveStart = rowIndex == view.selectedRow;
            }
        }
    }
    sheet.Finish();

    // ---- the ability-summary strip ----
    //
    // Everything the soldier already has, drawn along the bottom. Its own stop rather than part
    // of the tree: it is a different question ("what can this soldier do?") and it does not
    // share the tree's columns.
    bool anyPerk = false;
    int perkIndex = 0;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "perk")
            continue;
        if (!anyPerk) {
            b.BeginStop("perks");
            b.SetRegion("perks");
            anyPerk = true;
        }
        const std::string name = RecField(rec, "name");
        const std::string desc = RecField(rec, "desc");
        NodeVtable vt;
        vt.Type = &TextType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(name));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (!desc.empty())
            vt.OnTooltip = [desc]() { Narrator::Say(Narrator::Channel::Aid, desc); };
        // Indexed, not named: two abilities really can share a display name, and a duplicate
        // structural key would silently merge them into one node.
        b.AddItem(
            ControlId::Structural("promo/perk/" + std::to_string(perkIndex++)), std::move(vt));
    }

    if (start.IsValid())
        b.SetStart(std::move(start));
    return b.Build();
}

std::string PromotionName()
{
    return Vocab::ScreenPromotion;
}

const Recipe kPromotionRecipe{
    "promotion", ProbeFocused<GameUI::FindPromotionScreen>, BuildPromotion, PromotionName};

// ---- the Chosen dossier (UIChosenInfo) — docs/chosen-bond-recon.md ----
//
// Four tabs over one dossier. Every word is re-derived by X2AccessChosenReader from the screen's
// own SelectedChosen — the object it populated Flash from — so the reveal filter and the UNKNOWN
// CHOSEN placeholders come out exactly as the screen drew them. Native reads two integers: the
// selected tab (the cache discriminator, since SelectChosen re-pushes the whole panel without
// respawning a widget) and the tab count.
//
// Vanilla switches Chosen on the D-pad only and closes on Enter, Space and Escape alike, so the
// tab nodes' Enter is the one verb this recipe re-provides — through the screen's own
// SelectChosen(), which plays the sounds, moves the Flash highlight and refreshes the panel.

namespace {

constexpr const char* kChosenReaderClass = "X2AccessChosenReader";
WireCache gChosenWords(kChosenReaderClass, "DescribeChosenInfo");

const std::vector<WireRecord>& FetchChosenWords(const GameUI::ChosenInfoView& view)
{
    // Keyed on the screen, discriminated by the tab: the pointer set never changes on this
    // screen, so without `extra` the first Chosen's dossier would be served for every tab.
    return gChosenWords.Get({view.screen}, view.selected);
}

// The record of `kind` carrying `index`, optionally under a `which` section.
const WireRecord* FindIndexed(const std::vector<WireRecord>& records, const char* kind, int index,
    const char* which = nullptr)
{
    for (const WireRecord& rec : records) {
        if (RecField(rec, "kind") != kind)
            continue;
        if (which && RecField(rec, "which") != which)
            continue;
        if (atoi(RecField(rec, "index").c_str()) == index)
            return &rec;
    }
    return nullptr;
}

// A read-only "LABEL: value" line as one node — label part then value part, so the per-kind
// filter still applies and a missing half degrades to the other rather than to a bare colon.
// Returns whether anything was added.
bool AddLabelledLine(GraphBuilder& b, const std::string& id, const std::string& label,
    const std::string& value, std::function<void()> tooltip = nullptr)
{
    if (label.empty() && value.empty())
        return false;
    NodeVtable vt;
    vt.Type = &TextType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(label.empty() ? value : label));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    if (!label.empty() && !value.empty()) {
        vt.Announcements.emplace_back(NodeAnnouncement::Static(value));
        vt.Announcements.back().Kind = AnnouncementKinds::Value;
    }
    vt.OnTooltip = std::move(tooltip);
    b.AddItem(ControlId::Structural(id), std::move(vt));
    return true;
}

// A re-speak of a long description on Space, or nothing when there is none.
std::function<void()> SpeakAgain(const std::string& text)
{
    if (text.empty())
        return nullptr;
    return [text]() { Narrator::Say(Narrator::Channel::Aid, text); };
}

// The Continue node the dossier ends on: the SCREEN's own input path (OnUnrealCommand →
// OnContinue), which is where its close sound and nav-help teardown live.
void AddScreenContinue(GraphBuilder& b, const std::string& id, std::string label)
{
    if (label.empty())
        label = Vocab::PopupContinue();
    b.BeginStop("actions");
    NodeVtable vt;
    vt.Type = &ButtonType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(std::move(label)));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    vt.OnActivate = []() { GameUI::SendScreenCommand(gScreen, GameUI::kCmdEnter); };
    b.AddItem(ControlId::Structural(id), std::move(vt));
}

// One section of traits — strengths or weaknesses — as its own stop, the game's heading as the
// context and one node per trait. The unknown wording for an unrevealed trait arrives from the
// companion already substituted, so nothing here can leak a name the game withholds.
void AddTraitStop(GraphBuilder& b, const std::vector<WireRecord>& words, const char* which)
{
    std::string title;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") == "section" && RecField(rec, "which") == which) {
            title = RecField(rec, "title");
            break;
        }
    }
    bool any = false;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "trait" || RecField(rec, "which") != which)
            continue;
        if (!any) {
            b.BeginStop(which);
            b.PushContext(title);
            any = true;
        }
        // Space re-speaks the description alone: a long trait text is what a player most often
        // wants a second time, and the label-then-value readout is the whole thing.
        const std::string desc = RecField(rec, "desc");
        AddLabelledLine(b, std::string("chosen/") + which + "/" + RecField(rec, "index"),
            RecField(rec, "name"), desc, SpeakAgain(desc));
    }
    if (any)
        b.PopContext();
}

std::unique_ptr<GraphRender> BuildChosenInfo()
{
    const GameUI::ChosenInfoView view = GameUI::ReadChosenInfo(gScreen);
    const std::vector<WireRecord>& words = FetchChosenWords(view);

    GraphBuilder b;

    // The tab strip: four slots on the Flash stage, met Chosen first, UNKNOWN CHOSEN after.
    // Nothing joins gFocus — the tabs are Flash buttons the screen highlights itself through
    // SelectChosen, and the game's navigator never holds them.
    b.BeginStop("chosen");
    b.StartRow("chosen/tabs");
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "tab")
            continue;
        const int index = atoi(RecField(rec, "index").c_str());
        const bool unknown = !RecField(rec, "unknown").empty();
        std::string label = unknown ? RecField(rec, "label") : JoinParts(rec, {"name", "nick"});
        if (label.empty())
            label = Vocab::TabFallback(index);

        NodeVtable vt;
        vt.Type = &TabType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (unknown) {
            // On screen — a sighted player counts the greyed slots to learn how many Chosen are
            // unmet — but not actionable: vanilla's click on one wraps to Chosen 0, which is not
            // a verb worth re-providing.
            vt.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            vt.Announcements.back().Kind = AnnouncementKinds::Enabled;
        } else {
            const bool selected = RecField(rec, "selected") == "1";
            vt.Announcements.emplace_back(NodeAnnouncement(
                [selected]() { return selected ? std::string(Vocab::Selected) : std::string(); },
                false, AnnouncementKinds::Selected));
            vt.OnActivate = [index]() {
                CallCompanionVerb(gChosenWords, kChosenReaderClass, "SelectChosen", index);
            };
            // Read LIVE after the press: a flag captured at build time can only describe the
            // state before it.
            vt.StateText = [index]() {
                const std::vector<WireRecord>& fresh
                    = FetchChosenWords(GameUI::ReadChosenInfo(gScreen));
                const WireRecord* tab = FindIndexed(fresh, "tab", index);
                if (!tab)
                    return std::string();
                std::string line = JoinParts(*tab, {"name", "nick"});
                if (RecField(*tab, "selected") == "1")
                    AppendPhrase(line, Vocab::Selected);
                return line;
            };
        }
        b.AddItem(ControlId::Structural("chosen/tab/" + std::to_string(index)), std::move(vt));
    }
    b.EndRow();

    // The dossier — a document, so positions are suppressed (the mission summary's arrangement).
    b.BeginStop("dossier");
    b.PushContext("", "", /*positions*/ false);
    int added = 0;
    if (const WireRecord* id = FindRecord(words, "identity")) {
        // The DEFEATED badge rides as the value: present only when bDefeated, so an undefeated
        // Chosen's line ends on the nickname and nothing is said about an unlit badge.
        if (AddLabelledLine(b, "chosen/identity", JoinParts(*id, {"class", "name", "nick"}),
                RecField(*id, "defeated")))
            added++;
    }
    int statIndex = 0;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "stat")
            continue;
        if (AddLabelledLine(b, "chosen/stat/" + std::to_string(statIndex++),
                RecField(rec, "label"), RecField(rec, "value")))
            added++;
    }
    if (const WireRecord* k = FindRecord(words, "knowledge")) {
        // The meter is a percentage the game passes as a number; the current action is the
        // meter's own caption, already prefixed by the screen ("CURRENT ACTION: …").
        std::string value;
        const std::string percent = RecField(*k, "percent");
        if (!percent.empty())
            value = Vocab::Percent(atoi(percent.c_str()));
        AppendPhrase(value, RecField(*k, "action"));
        if (AddLabelledLine(b, "chosen/knowledge", RecField(*k, "label"), value))
            added++;
    }
    if (const WireRecord* h = FindRecord(words, "hunt")) {
        // No text operand at all on this meter — the game fills it to FragmentLevel and says
        // nothing — so the words are ours, keyed on the same number.
        std::string value;
        const std::string level = RecField(*h, "level");
        const std::string max = RecField(*h, "max");
        if (!level.empty() && !max.empty())
            value = Vocab::MeterLevel(atoi(level.c_str()), atoi(max.c_str()));
        if (AddLabelledLine(b, "chosen/hunt", RecField(*h, "label"), value))
            added++;
    }
    if (const WireRecord* f = FindRecord(words, "faction")) {
        if (AddLabelledLine(b, "chosen/faction", RecField(*f, "label"),
                JoinParts(*f, {"type", "name"})))
            added++;
    }
    if (added == 0) {
        // Recognised the screen, got no words — the companion is not loaded or the screen is
        // mid-build. Said out loud: the player still has to leave the screen, and the Continue
        // below is how.
        b.AddLabel(ControlId::Structural("chosen/none"),
            []() { return Vocab::SurfaceUnavailable(Vocab::SurfaceChosenReader); });
    }
    b.PopContext();

    AddTraitStop(b, words, "strengths");
    AddTraitStop(b, words, "weaknesses");

    std::string continueLabel;
    if (const WireRecord* c = FindRecord(words, "continue"))
        continueLabel = RecField(*c, "label");
    AddScreenContinue(b, "chosen/continue", continueLabel);

    return b.Build();
}

std::string ChosenInfoName()
{
    return NameFromHeader(
        FetchChosenWords(GameUI::ReadChosenInfo(gScreen)), Vocab::ScreenChosenInfoFallback);
}

// ---- soldier bonds (UISoldierBondScreen) — docs/chosen-bond-recon.md §1.4 ----
//
// THE ROSTER IS A TABLE and is emitted as one (GraphSheet, the personnel roster's arrangement):
// column 0 is the soldier and carries the whole row as extra parts; RANK, CLASS, COMPATIBILITY
// and COHESION sit under the game's own headings; a fifth, heading-less column holds the CREATE
// BOND button on exactly the rows the game shows it on. Two verbs vanilla leaves to the mouse
// come back here — making the bond (the button called DisableNavigation(), so Enter never reaches
// it) and changing the sort (controller constants only) — and the soldier cycle vanilla put on
// Tab and LeftShift, both displaced by the layer's own keys, comes back as Left/Right on the
// soldier node, only while the game itself offers it.

constexpr const char* kBondReaderClass = "X2AccessBondReader";
WireCache gBondWords(kBondReaderClass, "DescribeBonds");
WireCache gBondConfirmWords(kBondReaderClass, "DescribeBondConfirm");

const std::vector<WireRecord>& FetchBondWords(const GameUI::BondScreenView& view)
{
    // Rows respawn on every sort, switch and refresh (ClearItems + a fresh panel per soldier), so
    // their pointers are the key; the screen's soldier is the discriminator, because the header
    // describes them and a switch that happened to land every new row on an old address would
    // otherwise keep the previous soldier's name.
    return FetchWordsKeyedOnRows(gBondWords, view.screen, view.rows, view.unitId);
}

bool CallBondVerb(const char* funcName, int value)
{
    return CallCompanionVerb(gBondWords, kBondReaderClass, funcName, value);
}

SheetConfig BondSheetConfig()
{
    return SheetConfig{Vocab::TableBlank, Vocab::RoleTable, &TextType()};
}

// A read-only cell of the bond sheet.
NodeVtable BondCell(const std::string& text)
{
    NodeVtable vt;
    vt.Type = &TextType();
    vt.Announcements.emplace_back(NodeAnnouncement::Static(text));
    vt.Announcements.back().Kind = AnnouncementKinds::Label;
    return vt;
}

// The sort-header line the personnel roster settled on: "sort by RANK, ascending".
std::string SortLine(const WireRecord& rec)
{
    std::string line = std::string(Vocab::PersonnelSortBy) + " " + RecField(rec, "label");
    if (RecField(rec, "selected") == "1")
        AppendPhrase(line,
            RecField(rec, "desc") == "1" ? Vocab::SortDescending : Vocab::SortAscending);
    return line;
}

std::string BondSoldierLine(const std::vector<WireRecord>& words)
{
    const WireRecord* soldier = FindRecord(words, "soldier");
    return soldier ? JoinParts(*soldier, {"rank", "name"}) : std::string();
}

std::unique_ptr<GraphRender> BuildBondScreen()
{
    const GameUI::BondScreenView view = GameUI::ReadBondScreen(gScreen);
    const std::vector<WireRecord>& words = FetchBondWords(view);
    const WireRecord* header = FindRecord(words, "header");
    const WireRecord* soldier = FindRecord(words, "soldier");
    // Both gates are the GAME's: cycle is UpdateNavHelp's own HasSoldiersToCycleThrough outside
    // the squad screens, switch is OnUnrealCommand's !IsInSquadScreen().
    const bool canCycle = soldier && RecField(*soldier, "cycle") == "1";
    const bool canSwitch = soldier && RecField(*soldier, "switch") == "1";
    std::string bondLabel = header ? RecField(*header, "bondlabel") : std::string();
    if (bondLabel.empty())
        bondLabel = Vocab::BondCreateFallback;

    GraphBuilder b;

    // Whose bonds, and with whom. A spinner while the game offers the soldier cycle, plain text
    // otherwise.
    b.BeginStop("soldier");
    b.PushContext("", "", /*positions*/ false);
    {
        std::string line = BondSoldierLine(words);
        if (line.empty())
            line = Vocab::SoldierFallback;
        NodeVtable vt;
        vt.Type = canCycle ? &SpinnerType() : &TextType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(line));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        if (canCycle) {
            // NextSoldier()/PrevSoldier() through the companion — the game's own CycleToSoldier,
            // which also re-points every armory screen underneath at the new soldier.
            // NO StateText, on purpose: the armory family's cycle watch (avenger.cpp,
            // PollSoldierCycle) is the ONE place a soldier switch is spoken, whichever input made
            // it, and the bond screen is on its list. A StateText here said the new soldier a
            // second time in different words (rank and name, then the watch's line).
            vt.OnAdjust = [](int sign, bool) { CallBondVerb("CycleSoldier", sign > 0 ? 1 : -1); };
        }
        b.AddItem(ControlId::Structural("bonds/soldier"), std::move(vt));
    }
    if (const WireRecord* mate = FindRecord(words, "bondmate")) {
        // The panel's level is a digit inside the icon and its cohesion a bar — both get words.
        // With no bondmate the record carries the title alone (the game's own "No bondmate").
        std::string value;
        const std::string level = RecField(*mate, "level");
        if (!level.empty())
            value = Vocab::BondLevel(atoi(level.c_str()));
        AppendPhrase(value, JoinParts(*mate, {"name", "nick", "rank", "class", "compat"}));
        const std::string cohesion = RecField(*mate, "cohesion");
        if (!cohesion.empty())
            AppendPhrase(value, Vocab::Percent(atoi(cohesion.c_str())));
        AddLabelledLine(b, "bonds/bondmate", RecField(*mate, "title"), value);
    }
    b.PopContext();

    // The sort header — the personnel roster's stop, word for word, over this screen's five
    // UIFlipSortButtons (which retain Label, bArrowVisible and bArrowFlipped).
    bool anySort = false;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "sort" || RecField(rec, "label").empty())
            continue;
        const int index = atoi(RecField(rec, "index").c_str());
        if (!anySort) {
            b.BeginStop("sort");
            b.StartRow("bonds/sort");
            anySort = true;
        }
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(SortLine(rec)));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // The header's own mouse handler: deselects the others, flips when already selected,
        // re-sorts. Re-read afterwards rather than closing over the flag.
        vt.OnActivate = [index]() { CallBondVerb("ClickBondSort", index); };
        vt.StateText = [index]() {
            const std::vector<WireRecord>& fresh
                = FetchBondWords(GameUI::ReadBondScreen(gScreen));
            const WireRecord* rec = FindIndexed(fresh, "sort", index);
            return rec ? SortLine(*rec) : std::string();
        };
        b.AddItem(ControlId::Structural("bonds/sort/" + std::to_string(index)), std::move(vt));
    }
    if (anySort)
        b.EndRow();

    b.BeginStop("list");
    if (view.rows.empty()) {
        // The game draws an empty list and no line here, so the line is ours.
        std::string text = Vocab::BondsEmpty;
        text += ". ";
        text += CommodityLeaveHintText();
        b.AddLabel(ControlId::Structural("bonds/empty"), [text]() { return text; });
        AddResourceStop(b);
        return b.Build();
    }

    // The companion's headings, in the row's own cell order, with a BLANK fifth for the CREATE
    // BOND column the screen draws no heading over (positional, so the blank is sent, not
    // dropped).
    std::vector<std::string> columns;
    if (const WireRecord* cols = FindRecord(words, "cols"))
        columns = RecFieldAll(*cols, "col");

    GraphSheet sheet(b, "bonds/", BondSheetConfig());
    sheet.Region("", columns);

    ControlId start;
    bool haveStart = false;
    const int rowCount = static_cast<int>(view.rows.size());
    int position = 0;

    for (const GameUI::BondRow& row : view.rows) {
        const WireRecord* rec = FindIndexed(words, "row", row.index);
        // Name then nickname, joined here so an absent nickname takes its separator with it —
        // the row's own two Flash fields. The rank is cells[0] and never part of this.
        std::string name = rec ? JoinParts(*rec, {"name", "nick"}) : std::string();
        if (name.empty())
            name = Vocab::SoldierFallback;
        std::vector<std::string> cells
            = rec ? RecFieldAll(*rec, "cell") : std::vector<std::string>();
        // The wire's own column order (X2AccessBondReader.AppendColumns): rank, class,
        // compatibility, cohesion — and cohesion arrives as the bare percentage the bar is filled
        // to, so it takes its unit here.
        if (cells.size() >= 4 && !cells[3].empty())
            cells[3] = Vocab::Percent(atoi(cells[3].c_str()));

        const int index = row.index;
        const bool offered = row.bondOffered && !row.disabled;
        position++;

        NodeVtable primary;
        primary.Type = &ButtonType();
        primary.Announcements.emplace_back(NodeAnnouncement::Static(name));
        primary.Announcements.back().Kind = AnnouncementKinds::Label;
        for (size_t c = 0; c < cells.size() && c < 4; c++) {
            if (cells[c].empty())
                continue;
            primary.Announcements.emplace_back(NodeAnnouncement::Static(cells[c]));
            primary.Announcements.back().Kind = AnnouncementKinds::Value;
        }
        if (offered) {
            // The CREATE BOND button as an attention part: a whole affordance a sighted player
            // sees on the row, heard here without arrowing right for it.
            primary.Announcements.emplace_back(NodeAnnouncement::Static(bondLabel));
            primary.Announcements.back().Kind = kKindAttention;
        }
        if (row.disabled) {
            primary.Announcements.emplace_back(NodeAnnouncement::Static(Vocab::Disabled));
            primary.Announcements.back().Kind = AnnouncementKinds::Enabled;
        }
        // Enter on the row: the bond when the game offers one — the prominent button IS what a
        // sighted player clicks on that row — else vanilla's own Enter (switch the page to this
        // soldier) where vanilla allows it. Shift+Enter is the switch regardless, so a row that
        // offers a bond keeps the other verb too.
        if (offered)
            primary.OnActivate = [index]() { CallBondVerb("ConfirmBond", index); };
        else if (canSwitch)
            primary.OnActivate = [index]() { CallBondVerb("SwitchSoldier", index); };
        if (canSwitch)
            primary.OnActivateShift = [index]() { CallBondVerb("SwitchSoldier", index); };
        // A sheet is raw mode underneath and stamps no positions; "4 of 20" is one of the facts a
        // player most wants on a roster, so it is added explicitly under the position kind.
        primary.Announcements.emplace_back(
            NodeAnnouncement::Static(Vocab::Position(position, rowCount)));
        primary.Announcements.back().Kind = AnnouncementKinds::Position;

        // Explicit LOGICAL columns: an empty cell is simply not emitted (a sparse column is not
        // landable — the personnel roster's rule) while the columns after it keep their numbers,
        // and the CREATE BOND cell is a real button rather than a text producer.
        std::vector<std::pair<int, NodeVtable>> cellNodes;
        for (size_t c = 0; c < cells.size() && c < 4; c++) {
            if (!cells[c].empty())
                cellNodes.emplace_back(static_cast<int>(c) + 1, BondCell(cells[c]));
        }
        if (offered) {
            NodeVtable bond;
            bond.Type = &ButtonType();
            bond.Announcements.emplace_back(NodeAnnouncement::Static(bondLabel));
            bond.Announcements.back().Kind = AnnouncementKinds::Label;
            bond.OnActivate = [index]() { CallBondVerb("ConfirmBond", index); };
            cellNodes.emplace_back(5, std::move(bond));
        }
        sheet.RowAt(std::move(primary), row.handle, std::move(cellNodes));

        // Every cell inherits the row's list index: acting from column 3 must act on the row you
        // are in, and the write-back is what the screen's own handlers read.
        for (int col = 0; col <= 5; col++) {
            std::string key = GraphSheet::RowKey("bonds/", row.handle, col);
            gFocus[key] = FocusTarget{index, nullptr, false, nullptr};
            if (col == 0 && !haveStart && (index == view.selected || position == 1)) {
                start = ControlId::Referenced(row.handle, key);
                haveStart = index == view.selected;
            }
        }
    }
    sheet.Finish();

    // Land on the roster: the screen name already carries the soldier, and the list is what the
    // player came to act on.
    if (start.IsValid())
        b.SetStart(std::move(start));

    AddResourceStop(b);
    return b.Build();
}

std::string BondScreenName()
{
    return NameFromHeader(
        FetchBondWords(GameUI::ReadBondScreen(gScreen)), Vocab::ScreenBondsFallback());
}

bool SetBondListIndex(void* screen, int index)
{
    return GameUI::SetBondSelection(GameUI::ReadBondScreen(screen), index);
}

// ---- bond confirmation (UISoldierBondConfirmScreen) — docs/chosen-bond-recon.md §1.5 ----
//
// Two soldiers, the benefits the new level brings, CONFIRM BOND. Enter and Escape are the
// SCREEN's own input path: ConfirmClicked runs the level-1 creation or the Training Center
// project and then the poster dialog, and Cancel() empties the staff slots this screen may have
// been opened from — a Click() on the button or a CloseScreen() poke would lose one of those.

const std::vector<WireRecord>& FetchBondConfirmWords()
{
    return gBondConfirmWords.Get({gScreen});
}

std::unique_ptr<GraphRender> BuildBondConfirm()
{
    const std::vector<WireRecord>& words = FetchBondConfirmWords();

    GraphBuilder b;
    b.BeginStop("bond");
    b.PushContext("", "", /*positions*/ false);
    int added = 0;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "soldier")
            continue;
        const std::string line = JoinParts(rec, {"rank", "class", "name"});
        if (line.empty())
            continue;
        b.AddLabel(ControlId::Structural("bondconfirm/soldier/" + RecField(rec, "index")),
            [line]() { return line; });
        added++;
    }
    b.PopContext();

    bool anyBenefit = false;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "benefit")
            continue;
        if (!anyBenefit) {
            std::string title;
            if (const WireRecord* heading = FindRecord(words, "benefits"))
                title = RecField(*heading, "label");
            b.PushContext(title);
            anyBenefit = true;
        }
        const std::string desc = RecField(rec, "desc");
        if (AddLabelledLine(b, "bondconfirm/benefit/" + RecField(rec, "index"),
                RecField(rec, "name"), desc, SpeakAgain(desc)))
            added++;
    }
    if (anyBenefit)
        b.PopContext();
    if (added == 0) {
        b.AddLabel(ControlId::Structural("bondconfirm/none"),
            []() { return Vocab::SurfaceUnavailable(Vocab::SurfaceBondReader); });
    }

    // The buttons: CONFIRM BOND on Enter, cancel on Escape — both through the screen's own
    // OnUnrealCommand. Labels are the companion's; the generic pair stands in when it answered
    // nothing, because a modal a blind player cannot leave is worse than one that reads badly.
    struct Choice {
        std::string label;
        int cmd;
    };
    std::vector<Choice> choices;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "button")
            continue;
        const std::string label = RecField(rec, "label");
        if (!label.empty())
            choices.push_back({label, atoi(RecField(rec, "cmd").c_str())});
    }
    if (choices.empty()) {
        choices.push_back({std::string(Vocab::PopupContinue()), GameUI::kCmdEnter});
        choices.push_back({std::string(Vocab::PopupDismiss), GameUI::kCmdEscape});
    }
    b.BeginStop("buttons");
    b.StartRow("bondconfirm/buttons");
    for (size_t i = 0; i < choices.size(); i++) {
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(choices[i].label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        vt.OnActivate = [cmd = choices[i].cmd]() { GameUI::SendScreenCommand(gScreen, cmd); };
        b.AddItem(
            ControlId::Structural("bondconfirm/button/" + std::to_string(i)), std::move(vt));
    }
    b.EndRow();
    return b.Build();
}

std::string BondConfirmName()
{
    return NameFromHeader(FetchBondConfirmWords(), Vocab::ScreenBondConfirmFallback());
}

// ---- the monthly report (UIResistanceReport) — docs/resistance-report-recon.md ----
//
// The council's report card: one document stop (date, supplies, bonus and penalty lines, the
// two activity lists, Avatar progress) and Continue. Every word is X2AccessReportReader's, taken
// through the screen's own functions and the two HQ states it reads; the recipe only lays them
// out. Enter is the screen's own input path — OnContinue closes AND pushes the Chosen page.

constexpr const char* kReportReaderClass = "X2AccessReportReader";
WireCache gReportWords(kReportReaderClass, "DescribeResistanceReport");

const std::vector<WireRecord>& FetchReportWords()
{
    return gReportWords.Get({gScreen});
}

// One "LABEL: value" line off a companion record, with a `max` field turning the value into a
// count against its maximum (the Avatar pips). Returns whether a node was added.
bool AddReportLine(GraphBuilder& b, const std::string& id, const WireRecord& rec)
{
    std::string value = RecField(rec, "value");
    const std::string max = RecField(rec, "max");
    if (!value.empty() && !max.empty())
        value = Vocab::Fraction(atoi(value.c_str()), atoi(max.c_str()));
    return AddLabelledLine(b, id, RecField(rec, "label"), value);
}

std::unique_ptr<GraphRender> BuildResistanceReport()
{
    const std::vector<WireRecord>& words = FetchReportWords();

    GraphBuilder b;
    b.BeginStop("report");
    b.PushContext("", "", /*positions*/ false);
    int added = 0;
    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "line")
            continue;
        if (AddReportLine(b, "report/line/" + RecField(rec, "index"), rec))
            added++;
    }
    if (added == 0) {
        b.AddLabel(ControlId::Structural("report/none"),
            []() { return Vocab::SurfaceUnavailable(Vocab::SurfaceReportReader); });
    }
    b.PopContext();

    std::string continueLabel;
    if (const WireRecord* c = FindRecord(words, "continue"))
        continueLabel = RecField(*c, "label");
    AddScreenContinue(b, "report/continue", continueLabel);
    return b.Build();
}

std::string ResistanceReportName()
{
    return NameFromHeader(FetchReportWords(), Vocab::ScreenMonthlyReportFallback);
}

// ---- the report's Chosen page (UIResistanceReport_ChosenEvents) ----
//
// One column per Chosen, met or not, then Continue. An unmet Chosen's column shows one phrase
// (UNKNOWN CHOSEN) and gets one node; a met one reads identity, the knowledge meter (both ends
// when it moved this month), any new knowledge level with its bullets, last month's activities,
// and the planned action under the screen's own PLANNED ACTIVITY heading. The first knowledge
// gain of a campaign draws a warning popup over all of it, and while that is up the screen's
// Enter dismisses the popup rather than closing — so the recipe leads with the popup's words and
// its button, and offers no Continue that would not do what it says.

WireCache gChosenEventsWords(kChosenReaderClass, "DescribeChosenEvents");

const std::vector<WireRecord>& FetchChosenEventsWords(const GameUI::ChosenEventsView& view)
{
    // Discriminated on the warning: dismissing it changes the graph (the Continue appears)
    // without respawning a single widget.
    return gChosenEventsWords.Get({view.screen}, view.warningShown ? 1 : 0);
}

std::unique_ptr<GraphRender> BuildChosenEvents()
{
    const GameUI::ChosenEventsView view = GameUI::ReadChosenEvents(gScreen);
    const std::vector<WireRecord>& words = FetchChosenEventsWords(view);

    GraphBuilder b;
    int added = 0;

    if (const WireRecord* warn = FindRecord(words, "warning")) {
        b.BeginStop("warning");
        b.PushContext("", "", /*positions*/ false);
        if (AddLabelledLine(b, "chosenevents/warning/title", RecField(*warn, "title"), ""))
            added++;
        if (AddLabelledLine(b, "chosenevents/warning/text", RecField(*warn, "text"), ""))
            added++;
        b.PopContext();
        // The popup's own button (ACCEPT), through the screen's input path: OnUnrealCommand
        // routes Enter to OnPopupButton while bShowChosenWarningPopup is set.
        std::string label = RecField(*warn, "button");
        if (label.empty())
            label = Vocab::PopupContinue();
        NodeVtable vt;
        vt.Type = &ButtonType();
        vt.Announcements.emplace_back(NodeAnnouncement::Static(label));
        vt.Announcements.back().Kind = AnnouncementKinds::Label;
        // ⚠ Live, ACCEPT did nothing while CONTINUE (the same Enter) closed the page, so the
        // press calls the popup button's own delegate, OnPopupButton, which is all that Enter
        // runs here. The Enter stays as the fallback for a build where the call cannot be made.
        vt.OnActivate = []() {
            const bool dismissed = GameUI::DismissChosenWarning(gScreen);
            if (!dismissed)
                GameUI::SendScreenCommand(gScreen, GameUI::kCmdEnter);
            gChosenEventsWords.Invalidate();
            LOG_INFO("MenuNavigator: chosen warning ACCEPT - %s, warning now %d",
                dismissed ? "OnPopupButton called" : "Enter sent",
                GameUI::ReadChosenEvents(gScreen).warningShown ? 1 : 0);
        };
        b.AddItem(ControlId::Structural("chosenevents/warning/button"), std::move(vt));
        added++;
    }

    for (const WireRecord& rec : words) {
        if (RecField(rec, "kind") != "column")
            continue;
        const std::string index = RecField(rec, "index");
        const std::string key = "chosenevents/" + index + "/";
        b.BeginStop("column" + index);
        b.PushContext("", "", /*positions*/ false);

        const std::string unknown = RecField(rec, "unknown");
        if (!unknown.empty()) {
            // The column for a Chosen not yet met draws this one phrase and nothing else.
            if (AddLabelledLine(b, key + "unknown", unknown, ""))
                added++;
            b.PopContext();
            continue;
        }

        if (AddLabelledLine(b, key + "identity", JoinParts(rec, {"class", "name", "nick"}),
                RecField(rec, "defeated")))
            added++;

        // The meter fills from last month's value to this one; when it moved, both ends are the
        // content (the Chosen summary's rule), otherwise the one number.
        const std::string before = RecField(rec, "before");
        const std::string after = RecField(rec, "after");
        std::string knowledge;
        if (!after.empty()) {
            knowledge = (!before.empty() && before != after)
                ? Vocab::KnowledgeChange(atoi(before.c_str()), atoi(after.c_str()))
                : Vocab::Percent(atoi(after.c_str()));
        }
        if (AddLabelledLine(b, key + "knowledge", RecField(rec, "knowlabel"), knowledge))
            added++;

        // A new knowledge level: the prefixed title, then its bullets (one to three).
        if (AddLabelledLine(b, key + "gain", RecField(rec, "gain"), ""))
            added++;
        int bulletIndex = 0;
        for (const std::string& bullet : RecFieldAll(rec, "bullet")) {
            if (AddLabelledLine(b, key + "bullet/" + std::to_string(bulletIndex++), bullet, ""))
                added++;
        }

        // Last month's activities under the game's own heading, one line each.
        if (AddLabelledLine(b, key + "activities", RecField(rec, "acthead"), ""))
            added++;
        int actIndex = 0;
        for (const std::string& act : RecFieldAll(rec, "act")) {
            if (AddLabelledLine(b, key + "act/" + std::to_string(actIndex++), act, ""))
                added++;
        }

        // The planned action: the heading as context, the name with its summary, the quote.
        const std::string action = RecField(rec, "action");
        const std::string summary = RecField(rec, "summary");
        const std::string quote = RecField(rec, "quote");
        if (!action.empty() || !summary.empty() || !quote.empty()) {
            b.PushContext(RecField(rec, "actionheader"), "", /*positions*/ false);
            if (AddLabelledLine(b, key + "action", action, summary, SpeakAgain(summary)))
                added++;
            if (AddLabelledLine(b, key + "quote", quote, ""))
                added++;
            b.PopContext();
        }
        b.PopContext();
    }

    if (added == 0) {
        b.BeginStop("column0");
        b.AddLabel(ControlId::Structural("chosenevents/none"),
            []() { return Vocab::SurfaceUnavailable(Vocab::SurfaceChosenReader); });
    }

    // No Continue while the warning is up — the companion withholds the record, because the
    // screen's Enter would dismiss the popup rather than close, and a node must do what it says.
    if (const WireRecord* c = FindRecord(words, "continue"))
        AddScreenContinue(b, "chosenevents/continue", RecField(*c, "label"));
    else if (added == 0)
        AddScreenContinue(b, "chosenevents/continue", std::string());

    return b.Build();
}

std::string ChosenEventsName()
{
    return NameFromHeader(FetchChosenEventsWords(GameUI::ReadChosenEvents(gScreen)),
        Vocab::ScreenChosenEventsFallback());
}

} // namespace

const Recipe kChosenInfoRecipe{"chosen dossier", ProbeFocused<GameUI::FindChosenInfoScreen>,
    BuildChosenInfo, ChosenInfoName};

// SetListIndex is the roster's; the header and the sort strip hang off plain panels.
const Recipe kBondScreenRecipe{"soldier bonds", ProbeFocused<GameUI::FindBondScreen>,
    BuildBondScreen, BondScreenName, SetBondListIndex};

const Recipe kBondConfirmRecipe{"bond confirm", ProbeFocused<GameUI::FindBondConfirmScreen>,
    BuildBondConfirm, BondConfirmName};

const Recipe kResistanceReportRecipe{"monthly report",
    ProbeFocused<GameUI::FindResistanceReportScreen>, BuildResistanceReport, ResistanceReportName};

const Recipe kChosenEventsRecipe{"chosen activity", ProbeFocused<GameUI::FindChosenEventsScreen>,
    BuildChosenEvents, ChosenEventsName};

} // namespace Recipes
} // namespace MenuNavigator
