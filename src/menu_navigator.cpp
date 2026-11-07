#include "menu_navigator.h"
#include "game_ui.h"
#include "geo_scanner.h"
#include "input_arbiter.h"
#include "keyboard_gate.h"
#include "recipes/recipe_context.h"
#include "recipes/recipes.h"
#include "tactical_hud.h"
#include "text_input.h"
#include "avenger.h"
#include "narrator.h"
#include "ue3_reflection.h"
#include "vocab.h"
#include "wire_record.hpp"
#include "log.h"

#include "Graph/GraphAnnouncer.hpp"
#include "Graph/GraphBuilder.hpp"
#include "Graph/GraphSheet.hpp"
#include "Graph/KeyGraph.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace MenuNavigator {

// ---- what the recipe TUs share with this one ----
//
// The eighteen screen recipes moved out to src/recipes/, one TU per surface family. What is
// left in this file is the state machine — probe, settle, attach, differ, detach — plus the
// handful of things a recipe reaches back for. Those live in the Recipes namespace so that the
// include graph states which they are: recipe_context.h declares exactly that set and no more.
// This file goes on naming them unqualified.
using namespace X2Access::Graph;
using namespace X2Access::Wire;
using namespace Recipes;

namespace Recipes {

// ---- the control-type registry (spec §3.3: one registry, key collisions are an error) ----

const ControlType& ButtonType()
{
    static const ControlType type{
        /*Key*/ Vocab::RoleButton.key,
        /*Order*/ {AnnouncementKinds::Label, AnnouncementKinds::Role, AnnouncementKinds::Enabled,
            AnnouncementKinds::Reason, kKindAttention, AnnouncementKinds::Value,
            AnnouncementKinds::Selected},
        /*Common*/ []() {
            return std::vector<NodeAnnouncement>{
                NodeAnnouncement(
                    []() { return std::string(Vocab::RoleButton); }, false, AnnouncementKinds::Role),
            };
        },
    };
    return type;
}

// The MOTD news line: pure information, no activation — its label IS the content.
const ControlType& TickerType()
{
    static const ControlType type{
        /*Key*/ Vocab::RoleTicker.key,
        /*Order*/ {AnnouncementKinds::Label, AnnouncementKinds::Role},
        /*Common*/ []() {
            return std::vector<NodeAnnouncement>{
                NodeAnnouncement(
                    []() { return std::string(Vocab::RoleTicker); }, false, AnnouncementKinds::Role),
            };
        },
    };
    return type;
}

// A value-carrying settings control ("checkbox", "slider", …): the value reads right after the
// role, before any unavailable/reason status. One factory — the types differ only in role word.
ControlType MakeValueType(const Vocab::Word& roleWord)
{
    return ControlType{
        /*Key*/ roleWord.key,
        /*Order*/ {AnnouncementKinds::Label, AnnouncementKinds::Role, AnnouncementKinds::Value,
            AnnouncementKinds::Enabled, AnnouncementKinds::Reason, AnnouncementKinds::Selected},
        /*Common*/ [role = &roleWord]() {
            return std::vector<NodeAnnouncement>{
                NodeAnnouncement([role]() { return std::string(*role); }, false,
                    AnnouncementKinds::Role),
            };
        },
    };
}

const ControlType& TabType()
{
    static const ControlType type = MakeValueType(Vocab::RoleTab);
    return type;
}

const ControlType& CheckboxType()
{
    static const ControlType type = MakeValueType(Vocab::RoleCheckbox);
    return type;
}

const ControlType& SliderType()
{
    static const ControlType type = MakeValueType(Vocab::RoleSlider);
    return type;
}

const ControlType& SpinnerType()
{
    static const ControlType type = MakeValueType(Vocab::RoleSpinner);
    return type;
}

const ControlType& DropdownType()
{
    static const ControlType type = MakeValueType(Vocab::RoleDropdown);
    return type;
}

// A plain informational row (settings description lines): no role word, label then value.
const ControlType& TextType()
{
    static const ControlType type{
        /*Key*/ "text",
        /*Order*/ {AnnouncementKinds::Label, AnnouncementKinds::Value, AnnouncementKinds::Enabled,
            AnnouncementKinds::Reason, AnnouncementKinds::Selected},
        /*Common*/ nullptr,
    };
    return type;
}

// A tactical-bar ability icon. No role word — the stop's own heading already says what these
// are, and thirty "button"s a mission would be pure noise. Value (cooldown / charges / hotkey)
// reads right after the name, availability after that.
const ControlType& AbilityType()
{
    static const ControlType type{
        /*Key*/ "ability",
        /*Order*/ {AnnouncementKinds::Label, AnnouncementKinds::Value, AnnouncementKinds::Enabled,
            AnnouncementKinds::Reason},
        /*Common*/ nullptr,
    };
    return type;
}

// ---- the attach state a recipe builder reads ----
//
// Three of this file's globals, and only three, are part of the recipe contract: the screen a
// Build() reads, the expanded-group set a GraphBuilder needs, and the focus write-back map a
// builder fills in as it goes. Everything else in the attach state below stays private to the
// state machine, which is why it is declared in the anonymous namespace and not the header.
void* gScreen = nullptr;
bool gSecondarySelfSpoke = false;

GraphState gState;

// Focus write-back targets, refreshed on every render (handles are only valid immediately after
// the read that produced them — never carried across frames).
std::unordered_map<std::string, FocusTarget> gFocus;
unsigned long long gCampaignStartMs = 0;

// The Space action for a control backed by a game panel: speak its hover tooltip. What a
// sighted player only learns on mouse-over (descriptions, why-disabled reasons) is announced
// ONLY here, never in the focus readout — the same information gating they get. The action
// owns the speech, per the kernel's tooltip contract; no tooltip → the action never speaks
// (and an absent action refuses silently upstream).
std::function<void()> PanelTooltipAction(void* handle)
{
    return [handle]() {
        std::string tip = GameUI::ReadPanelTooltip(handle);
        if (!tip.empty())
            Narrator::Say(Narrator::Channel::Aid, tip);
    };
}

// The same for a UIListItemString row, whose tooltip hangs off a DIFFERENT child (ButtonBG) —
// see ReadListItemTooltip. Wired on every list-row recipe so Space means one thing everywhere a
// list is on screen, and stays silent where the game registered nothing; SetDisabled(bDisabled,
// Reason) is the engine's standard why-greyed channel, so a row that grows a reason starts
// speaking it with no further change here.
std::function<void()> ListItemTooltipAction(void* handle)
{
    return [handle]() {
        std::string tip = GameUI::ReadListItemTooltip(handle);
        if (!tip.empty())
            Narrator::Say(Narrator::Channel::Aid, tip);
    };
}

} // namespace Recipes

namespace {

bool gAttached = false;
// The claims' other half: attached AND focused. Every menu recipe is focused for its whole
// attach, so for them this bit shadows gAttached exactly. An AMBIENT recipe (the tactical HUD)
// attaches with it FALSE — the gameplay layer keeps the keyboard — and Tab / Escape toggle it.
// While false, the navigator holds no claims, runs no differ and speaks nothing: attached means
// only "this recipe would win the probe", which is what lets the graph keep its position and
// its wire caches across a whole mission without ever contending with the tile cursor.
bool gFocused = false;
const Recipe* gActive = nullptr;   // the attached recipe
const Recipe* gPending = nullptr;  // the recipe currently settling toward attach
int gSettle = 0;             // consecutive ready polls before attach (§9 native settle debounce)
uint64_t gLastPollMs = 0;

// Detach→attach stopwatch. A screen change the player drives (Escape, a button) is silent until
// the next screen attaches, and that gap is the thing players actually report, so it is measured
// rather than guessed at: Attach logs the elapsed time and, while the gap is open, the poll logs
// what each candidate screen looks like so a long one says WHICH screen was not ready.
uint64_t gDetachMs = 0;
uint64_t gGapLogMs = 0;
uint64_t gLoadSaidMs = 0; // last "Loading" cue, 0 while none has been spoken this gap
bool gGated = false;      // the game had the UI gated as of the last poll
bool gCinematic = false;  // bCinematicMode as of the last poll — logged because it decides
                          // attachment per SCREEN rather than for the whole layer

std::unique_ptr<KeyGraph> gGraph;

// ---- arrival titles ----
//
// Four screens reach the player with no title of their own: the After Action report and the
// Geoscape (their recipes attach late, or come back as a resumed attach that skips the name), the
// class-intro cinematic (a card with no widgets, so no recipe can exist) and the photobooth. This
// watcher says the title once when the screen becomes the topmost one - a NEW instance, or for the
// Geoscape also the return from the Avenger - whether or not a recipe is attached by then. The
// screen it spoke for is remembered, and the recipe's own attach skips its name for that screen
// (AnnounceEntry), so the title is heard once and the landing still follows it.
void* gTitleSpokenFor = nullptr;
// The Geoscape instance whose title the watcher spoke, kept for as long as that instance stays on
// the stack. gTitleSpokenFor is consumed by the FIRST attach, and an alert attaching between the
// title and the tray took it: the tray's attach after the alert closed said "Geoscape" a second
// time for the same map. Comparison token only, never dereferenced.
void* gGeoTitleSpokenMap = nullptr;

std::string CinematicTitle()
{
    // The card swallows every key (UISoldierIntroCinematic.OnUnrealCommand returns true for all of
    // them; the matinee's own end event pops it), so the movie line's "Start skips" would promise
    // a skip that does not exist here.
    return Vocab::CinematicStart;
}

std::string PhotoboothTitle()
{
    std::string title = Vocab::GameString("UIPhotoboothBase", "m_PhotoboothTitle");
    AppendPhrase(title,
        KeyboardGate::ControllerMode() ? std::string(Vocab::PhotoboothLeavePad)
                                       : std::string(Vocab::PhotoboothLeave),
        ". ");
    return title;
}

std::string AfterActionTitle()
{
    return kAfterActionRecipe.ScreenName();
}

std::string GeoscapeTitle()
{
    return kGeoscapeRecipe.ScreenName();
}

struct ArrivalWatch {
    const char* className;
    std::string (*Title)();
    bool afterAvenger; // the Geoscape: coming back from the Avenger is an arrival too
    void* seen;        // the last instance announced
    bool armed;        // the screen has been away (not topmost) since the last announcement
};
ArrivalWatch gArrivals[] = {
    {"UIAfterAction", AfterActionTitle, false, nullptr, true},
    {"UIStrategyMap", GeoscapeTitle, true, nullptr, true},
    {"UISoldierIntroCinematic", CinematicTitle, false, nullptr, true},
    {"UIArmory_Photobooth", PhotoboothTitle, false, nullptr, true},
};
constexpr int kArrivalCount = sizeof(gArrivals) / sizeof(gArrivals[0]);
bool gSawAvenger = false;

// EVERY Geoscape title is held for a grace before it is spoken, and a departure inside the
// window - just before the arrival or during the hold - drops it: the departing line is the news,
// and "Geoscape" beside it names a screen the player never stood on. Three routes made the pair:
//  - a REPLACED instance whose flight lands a poll or more after it reaches the top (the POI
//    alert's FLY BACK TO <HQ>: the replacement came up in its normal state);
//  - a FRESH or RETURNED arrival whose flight starts on the same close (a mission blade's LAUNCH,
//    a Supply Drop's INVESTIGATE, a GOps CONFIRM, the Black Market raised just after the Bridge):
//    that path used to speak at once and never looked at the flight at all;
//  - the old instance read as gone for one poll (the stack walk goes blank while a popup is
//    pushed), which made a same-instance return look fresh. WatchArrivals now holds on a blank
//    read instead.
// Whether there was a departure is the clock watch's decision (GeoScanner::FlightUnderway, keyed
// on an airship really in flight, not on the flight UI a camera pan also sets), so the two can
// never disagree about it. The tray recipe does not attach while the hold stands (OnTick's probe
// waits), so a spoken title still leads the landing and the recipe's own attach skips the name.
// Comparison token only, never dereferenced.
void* gDeferredGeoTitle = nullptr;
uint64_t gDeferredGeoTitleMs = 0;
uint64_t gDeferredGeoGraceMs = 0;
// A replaced instance: its flight UI can land up to a second behind it.
constexpr uint64_t kFlightGraceMs = 1000;
// A fresh or returned arrival: the flight starts on the same close, logged 100-200 ms apart, so a
// shorter hold covers it without making every return from the Avenger wait a full second.
constexpr uint64_t kArrivalGraceMs = 600;

// A departure the title should give way to: one under way, or one spoken within the window
// before `sinceMs` (the "Avenger departing" then "Geoscape" order).
bool DepartureNear(uint64_t sinceMs)
{
    // The clock watch's flag is only as fresh as its last uncovered poll, so it counts only while
    // the map in front of the player is in its flight state too.
    if (GeoScanner::FlightUnderway()) {
        const GameUI::GeoscapeGate g = GameUI::ReadGeoscapeGate();
        if (g.map) {
            const GameUI::GeoClock c = GameUI::ReadGeoClock(g.map);
            if (c.valid && c.flight)
                return true;
        }
    }
    const uint64_t departed = GeoScanner::LastDepartureMs();
    return departed && departed + kFlightGraceMs >= sinceMs;
}

void SpeakArrivalTitle(void* screen, const std::string& title)
{
    if (title.empty())
        return;
    Narrator::Say(Narrator::Channel::Focus, title);
    gTitleSpokenFor = screen;
    LOG_INFO("MenuNavigator: arrival title for %p: %s", screen, title.c_str());
}

void WatchArrivals()
{
    if (Avenger::IsGridActive())
        gSawAvenger = true;

    // One walk for all four. Identity comes from where the class sits on the stack at all: a
    // screen a popup merely COVERS is still the same instance, so its title is not owed again
    // when the popup closes; only an instance that has left the stack forgets itself.
    const char* names[kArrivalCount];
    void* found[kArrivalCount];
    void* top = nullptr;
    for (int i = 0; i < kArrivalCount; i++)
        names[i] = gArrivals[i].className;
    // A blank walk is not "every screen left": hold, decide nothing. Taking it at its word reset
    // the map's identity, and the same instance coming back a poll later was greeted as a fresh
    // arrival.
    if (!GameUI::StackSnapshot(names, kArrivalCount, found, &top))
        return;

    if (gDeferredGeoTitle) {
        void* map = nullptr;
        for (int i = 0; i < kArrivalCount; i++)
            if (gArrivals[i].Title == GeoscapeTitle)
                map = found[i];
        if (map != gDeferredGeoTitle || map != top) {
            // Gone or covered before the grace ran out: whatever replaced it speaks for itself.
            gDeferredGeoTitle = nullptr;
        } else if (DepartureNear(gDeferredGeoTitleMs)) {
            LOG_INFO("MenuNavigator: held geoscape title for %p dropped - a flight began", map);
            gDeferredGeoTitle = nullptr;
            // Dropped, not owed: the departing line stood in for it. Without the mark, an alert
            // up on arrival took gTitleSpokenFor's place and the tray's attach after it said
            // "Geoscape" seven seconds after "Avenger departing" for the same map.
            gGeoTitleSpokenMap = map;
        } else if (GetTickCount64() - gDeferredGeoTitleMs >= gDeferredGeoGraceMs) {
            gDeferredGeoTitle = nullptr;
            SpeakArrivalTitle(map, GeoscapeTitle());
            gGeoTitleSpokenMap = map;
        }
    }

    for (int i = 0; i < kArrivalCount; i++) {
        ArrivalWatch& w = gArrivals[i];
        void* screen = found[i];
        if (!screen) {
            // Gone for good: a freed address may be handed to the next one, so the memory of this
            // instance must not outlive it.
            if (gTitleSpokenFor && gTitleSpokenFor == w.seen)
                gTitleSpokenFor = nullptr;
            if (w.afterAvenger)
                gGeoTitleSpokenMap = nullptr;
            w.seen = nullptr;
            w.armed = true;
            continue;
        }
        if (screen != top) {
            w.armed = true;
            continue;
        }
        if (!w.armed)
            continue;
        w.armed = false;
        const bool fresh = screen != w.seen;
        const bool returned = w.afterAvenger && gSawAvenger;
        // ⛔ A new Geoscape instance that REPLACES the old one with no gap is not an arrival. The
        // game spawns a fresh UIStrategyMap on a flight start as well as on a return from the
        // Avenger (XComHQPresentationLayer.StrategyMap_FinishTransitionEnter), and a sighted
        // player sees the same globe carry on - "Geoscape" was spoken again between the contact
        // confirm closing and "Avenger departing". An arrival needs evidence the player was
        // elsewhere: the old instance was seen gone (w.seen reset to null above), or the Avenger
        // grid was the current screen since the last announcement.
        // Any Geoscape title - replaced, fresh or returned - waits out the grace above.
        const bool replacedInPlace = fresh && w.afterAvenger && w.seen && !returned;
        w.seen = screen;
        if (w.afterAvenger)
            gSawAvenger = false;
        if (!fresh && !returned)
            continue;
        if (w.afterAvenger) {
            const uint64_t nowMs = GetTickCount64();
            if (DepartureNear(nowMs)) {
                LOG_INFO("MenuNavigator: %s instance %p came up with a flight - not an arrival",
                    w.className, screen);
                // Same as a held title dropped for a flight: this map is not owed its title.
                gGeoTitleSpokenMap = screen;
                continue;
            }
            gDeferredGeoTitle = screen;
            gDeferredGeoTitleMs = nowMs;
            gDeferredGeoGraceMs = replacedInPlace ? kFlightGraceMs : kArrivalGraceMs;
            LOG_INFO("MenuNavigator: %s instance %p (%s) - title held for a flight", w.className,
                screen, replacedInPlace ? "replaced in place" : "arrival");
            continue;
        }
        SpeakArrivalTitle(screen, w.Title());
    }
}

// What the last GATE detach took away (the stack's input block or a movie, not a screen opening on
// top): the recipe, the screen instance and when. Attach compares against it to tell a return
// from an arrival. Comparison tokens only, never dereferenced.
const Recipe* gGateDetachRecipe = nullptr;
void* gGateDetachScreen = nullptr;
uint64_t gGateDetachMs = 0;
constexpr uint64_t kGateQuietMs = 60000;

// The recipe the last Detach took away, and when. ConfirmNarrativeContent pops the narrative
// screen and then runs the difficulty screen's OnDifficultyConfirm, which starts the campaign
// and leaves that screen on top, covered by the load fade, for the intro to come. Attaching to
// it read "SELECT DIFFICULTY" and a row at the player AFTER they had pressed CONTINUE.
constexpr uint64_t kCampaignStartQuietMs = 8000;

// When the player last pressed a save row on the load list (Recipes::NoteLoadStarted), 0 when no
// load is pending. A main-menu or pause-menu attach inside kLoadStartQuietMs of it is the menu
// uncovered by the list popping itself as the load begins, not an arrival.
uint64_t gLoadStartedMs = 0;
constexpr uint64_t kLoadStartQuietMs = 30000;

// When the player last ACCEPTED a dialog (Recipes::NoteDialogAccepted), 0 when none is pending.
// Accepting "Exit to Main Menu?" hides the pause menu and disconnects 0.15 s later, but the dialog
// popping uncovers the pause menu first, and its resumed attach read "Exit to Main Menu, button,
// 8 of 9" a moment before the main menu (NS-104). A pause menu RESUMED inside the window is quiet.
uint64_t gDialogAcceptMs = 0;
constexpr uint64_t kDialogAcceptQuietMs = 5000;

// When the pause menu recipe last detached (0 = never): the unit reader re-reads the selected soldier
// when the mission HUD comes back within a few seconds of it, so Escape closing the pause menu in
// mouse mode is not silent (NS-104).
uint64_t gPauseDetachMs = 0;

// Set by a node's handler (Recipes::RequestAmbientExit) and consumed by Recipes::OnActivate once
// the handler has returned.
bool gAmbientExitRequested = false;

// The frame differ's memory (spec A4/§7.3): the identity last spoken.
ControlId gLastSpoken;

// The quiet window after an activation on a Recipe::quietActivationRebuild screen whose rebuilt
// render lost the activated node: the node pressed, and when the window closes. While open, the
// differ speaks nothing and restores focus to that node the moment it is back. Closed by a
// player move (SpeakMove), Detach, or the clock.
ControlId gQuietActivated;
uint64_t gQuietUntilMs = 0;
constexpr uint64_t kActivationQuietMs = 3000;

// A player action ends the window: focus must never jump back onto the pressed node after the
// player has moved, pressed again, or left or entered the layer.
void ClearActivationQuiet()
{
    gQuietUntilMs = 0;
    gQuietActivated = {};
}

// The live-part watch (spec §3.2 "LIVE part"): the focused node's live announcement parts as
// last spoken, keyed by kind (or declaration index for kindless parts). When a rebuilt render
// resolves a different text for a watched part, the navigator speaks just that part.
std::unordered_map<std::string, std::string> gLiveBase;

// Focus PARKED on a screen that another screen covered. A pushed screen — the personnel picker
// a covert action slot opens, the armory, any popup — takes focus off the one beneath, its
// recipe's probe fails and the navigator detaches, which throws the cursor away. Coming back
// then landed on the recipe's start node, not the control the player pressed: on the covert
// actions screen that is the action list, where the next arrow empties the slots just filled.
// So a detach from a screen that is still live on the stack keeps its cursor here, and the
// attach that returns to that same instance resumes it.
//
// ⛔ Keyed on the screen INSTANCE, and valid only while that instance stays live on the stack
// without a break — PruneParkedFocus checks every poll. A removed screen's address can be reused
// by the next one, so the first poll that does not find it drops the entry for good. The cursor
// is kept WithoutReferences for the same reason: widget pointers do not survive the gap, the
// structural keys do.
struct ParkedFocus {
    const Recipe* recipe;
    void* screen;
    GraphState state;
};
std::vector<ParkedFocus> gParked;
constexpr std::size_t kMaxParked = 8; // deeper than any push chain the game builds

// The Geoscape's cursor by STRUCTURAL KEY, which for a tray icon is its pin's ObjectID
// ("geoscape/e<id>"), kept across map INSTANCES. The parked cursor above is per instance and
// cannot cover the Geoscape: the game spawns a fresh UIStrategyMap around flights and returns from
// the Avenger, and (read from the code, unmeasured) a detach on a poll whose stack walk came back
// blank refuses to park, because the map does not read as on the stack. So the
// tray landed on its first icon after every alert and blade. A non-resumed attach to the Geoscape
// suggests this key; the kernel consumes the suggestion either way and falls back to the start
// node when the entity is gone. A string, never a pointer.
std::string gGeoFocusKey;

// Where the Avenger was parked at the last successful Geoscape attach (XComHQ.CurrentLocation's
// ObjectID, the key a tray pin carries), 0 for not known yet. The focus memory above is right after
// an alert or a blade and wrong after a LANDING: after the Supply Drop and Eastern U.S. flights the
// tray came back on the site the player had left, and nothing said the Avenger had arrived. The
// location changes only by flying (OnXComLeaveSite empties it, OnXComEnterSite sets it), so an
// attach that finds it moved is a landing: focus goes to the landing site and the line leads.
// Dropped with gGeoFocusKey, for the same reason: another save's ObjectIDs name other things.
int gGeoAvengerSite = 0;
// The landing line the next AnnounceEntry speaks after the title, empty for none.
std::string gGeoLandingLine;

void ForgetGeoFocus()
{
    gGeoFocusKey.clear();
    gGeoAvengerSite = 0;
    gGeoLandingLine.clear();
}

constexpr int kSettlePolls = 2;
constexpr uint64_t kPollIntervalMs = 100;

// ---- shared speech/focus plumbing ----

void WriteBackFocus(const GraphNode* node)
{
    if (!node)
        return;
    auto it = gFocus.find(node->Id.StructuralKey);
    if (it == gFocus.end())
        return;
    const FocusTarget& target = it->second;
    if (target.custom) {
        target.custom();
        return;
    }
    if (target.listIndex >= 0) {
        if (gActive->SetListIndex)
            gActive->SetListIndex(gScreen, target.listIndex);
        return;
    }
    if (target.clearList && gActive->SetListIndex)
        gActive->SetListIndex(gScreen, -1);
    if (target.button && !GameUI::FocusButton(target.button)) {
        static int sWarned = 0;
        if (sWarned++ < 3)
            LOG_WARN("MenuNavigator: focus write-back failed for \"%s\"",
                     node->Id.StructuralKey.c_str());
    }
}

void RefreshLiveBaseline(const GraphNode* node)
{
    gLiveBase.clear();
    if (!node)
        return;
    std::vector<NodeAnnouncement> parts = GraphAnnouncer::EffectiveAnnouncements(node);
    for (std::size_t i = 0; i < parts.size(); i++) {
        if (!parts[i].Live || !parts[i].Text)
            continue;
        std::string key = parts[i].Kind.empty() ? ("#" + std::to_string(i)) : parts[i].Kind;
        gLiveBase[key] = parts[i].Text();
    }
}

// The focused node's live parts against the baseline: a changed part speaks alone (queued —
// game-driven changes are async, spec A7) and updates the baseline.
void WatchLiveParts(const GraphNode* node)
{
    if (!node)
        return;
    std::vector<NodeAnnouncement> parts = GraphAnnouncer::EffectiveAnnouncements(node);
    for (std::size_t i = 0; i < parts.size(); i++) {
        if (!parts[i].Live || !parts[i].Text)
            continue;
        std::string key = parts[i].Kind.empty() ? ("#" + std::to_string(i)) : parts[i].Kind;
        std::string text = parts[i].Text();
        auto it = gLiveBase.find(key);
        if (it == gLiveBase.end()) {
            gLiveBase.emplace(std::move(key), std::move(text));
            continue;
        }
        if (it->second != text) {
            it->second = text;
            if (!text.empty())
                Narrator::Say(Narrator::Channel::Aid, text);
        }
    }
}

// Speak a focus change and update the differ memory so the differ stays silent about it
// (spec A4: announce exactly once, no matter what caused the change).
void SpeakMove(const GraphNode* from, const GraphNode* to, const std::string& transition)
{
    if (!to)
        return;
    ClearActivationQuiet(); // a spoken move ends any post-activation quiet window
    std::string line = GraphAnnouncer::Compose(from, to, transition);
    if (!line.empty())
        Narrator::Say(Narrator::Channel::Focus, line);
    gLastSpoken = to->Id;
    RefreshLiveBaseline(to);
}

// Keep the attached recipe's cursor if its screen is only being COVERED — still live on the
// stack — rather than closed. A screen the stack does not manage is never parked.
//
// `covered` is the probe-failed detach: something else took the keys while this screen stayed
// where it was. ⛔ The stack walk goes BLANK while a pushed screen is not yet inited (the game
// builds the personnel picker for about a second: "stack valid 0" in the gap log) and the detach
// lands on exactly that poll, so "not on the stack" there was a blank read, not the screen
// leaving. It parked nothing, and the return came back on the first section (NS-095: a covert
// slot's picker, the squad's soldier picker and armory). A blank walk therefore parks on the
// covered path; PruneParkedFocus drops the entry on the first poll that reads the stack without
// the screen, so a screen that really closed behind the blank walk is forgotten as before. Gate
// and error detaches keep the strict test.
void ParkFocus(bool covered = false)
{
    if (!gAttached || !gActive || !gScreen || !gState.CurKey.IsValid())
        return;
    if (!GameUI::IsScreenOnStack(gScreen) && !(covered && !GameUI::StackReadable())) {
        LOG_INFO("MenuNavigator: park refused on %s (covered %d, stack readable %d)",
            gActive->logName, covered ? 1 : 0, GameUI::StackReadable() ? 1 : 0);
        return;
    }
    std::erase_if(gParked, [](const ParkedFocus& p) { return p.screen == gScreen; });
    if (gParked.size() >= kMaxParked)
        gParked.erase(gParked.begin());
    gParked.push_back({gActive, gScreen, gState.WithoutReferences()});
    LOG_INFO("MenuNavigator: parked focus on %s at \"%s\"", gActive->logName,
        gState.CurKey.StructuralKey.c_str());
}

// Drop every parked cursor whose screen has left the stack. Every poll, attached or not: a gap
// between two checks is exactly the window in which a freed address could be handed on.
void PruneParkedFocus()
{
    // A blank walk says nothing about any screen (it goes empty for a poll while a popup is
    // pushed); dropping every park on it threw away the cursor the popup was covering.
    if (!GameUI::StackReadable())
        return;
    std::erase_if(gParked, [](const ParkedFocus& p) {
        if (GameUI::IsScreenOnStack(p.screen))
            return false;
        LOG_INFO("MenuNavigator: dropped parked focus on %s (screen left the stack)",
            p.recipe->logName);
        return true;
    });
}

// The parked cursor for this recipe on this screen instance, taken out of the park; empty when
// there is none.
std::optional<GraphState> TakeParkedFocus(const Recipe* recipe, void* screen)
{
    for (auto it = gParked.begin(); it != gParked.end(); ++it) {
        if (it->recipe == recipe && it->screen == screen) {
            GraphState state = std::move(it->state);
            gParked.erase(it);
            return state;
        }
    }
    return std::nullopt;
}

void Detach(bool covered = false)
{
    const char* name = gActive ? gActive->logName : "?";
    if (gAttached && gActive == &kPauseMenuRecipe)
        gPauseDetachMs = GetTickCount64();
    // Tray ENTITY keys only ("geoscape/e<ObjectID>"): a slot key names a position, not a place,
    // and the scan, action and HUD stops are not where an alert took the player from.
    if (gAttached && gActive == &kGeoscapeRecipe
        && gState.CurKey.StructuralKey.rfind("geoscape/e", 0) == 0)
        gGeoFocusKey = gState.CurKey.StructuralKey;
    // A pending load survives its confirmation dialog, and the quiet window restarts when that
    // dialog goes: the player may read "CONFIRM LOAD GAME" for longer than kLoadStartQuietMs, and
    // a window that ran from the row press had expired by the confirm (live 2026-11-04: two
    // minutes on the dialog, then the pause menu was announced again two seconds before the
    // map travel took it away). A declined load re-attaches the list, which clears the pending
    // load itself.
    if (gAttached && gActive == &kDialogRecipe && gLoadStartedMs)
        gLoadStartedMs = GetTickCount64();
    if (gAttached && gActive && gActive->OnDetach)
        gActive->OnDetach();
    ParkFocus(covered);
    ClearGeoscapeHover();
    GeoScanner::DisarmRing();
    // The alert text cache is keyed on symbol+path+name, which is self-invalidating for a
    // REPLACED alert — but a second alert of the same kind, raised after the first closed,
    // reuses all three, so without this it would be answered from the first one's reading.
    GameUI::ResetAlertTextCache();
    // Same argument one layer up: the companion-word caches are keyed on widget POINTERS, and
    // the screen those pointers named is exactly what has just gone away. UE3 reuses freed
    // addresses, so a warm cache is one recycled pointer set away from speaking the previous
    // screen's words at a player who cannot see that they are wrong. Costs at most one outbound
    // call per screen entry, which the first render was going to make anyway.
    InvalidateWireCaches();
    gAttached = false;
    gFocused = false;
    gActive = nullptr;
    gPending = nullptr;
    gGraph.reset();
    gFocus.clear();
    gLiveBase.clear();
    gLastSpoken = {};
    ClearActivationQuiet();
    gSettle = 0;
    gDetachMs = GetTickCount64();
    gGapLogMs = 0;
    gLoadSaidMs = 0;
    // The screen we were on is gone, so every finder's cache is suspect exactly now. Without
    // this, the next screen is found only when the finder's own second happens to elapse.
    GameUI::HintScreenChange();
    LOG_INFO("MenuNavigator: detached from %s", name);
}

// Screen name first (the user just landed here), then the landing readout queued behind it
// (§9 standardized first-focus). Shared by a menu recipe's attach and an
// ambient recipe's Tab focus entry, which are the same moment to the player.
//
// A RESUMED attach — back on a screen whose focus was parked while something covered it — skips
// the name: the player never left this screen in their own mind, and the control they come back
// to (a slot now holding the soldier they just picked) is the news.
void AnnounceEntry(bool resumed = false, bool quiet = false)
{
    // The arrival watcher may have said this screen's title already; once is the rule.
    // For the Geoscape, once per map INSTANCE (gGeoTitleSpokenMap), since an alert's attach in
    // between consumes gTitleSpokenFor.
    const bool titleSpoken = (gTitleSpokenFor && gTitleSpokenFor == gScreen)
        || (gActive == &kGeoscapeRecipe && gGeoTitleSpokenMap && gGeoTitleSpokenMap == gScreen);
    gTitleSpokenFor = nullptr;
    if (!resumed && !quiet && !titleSpoken)
        Narrator::Say(Narrator::Channel::Focus, gActive->ScreenName());
    // The Avenger's landing (Attach found it parked somewhere new): after the title, before the
    // pin it lands on, which is the landing site itself whenever the tray holds it.
    if (!gGeoLandingLine.empty() && !quiet)
        Narrator::Say(Narrator::Channel::Focus, gGeoLandingLine);
    gGeoLandingLine.clear();
    GraphNode* landing = gGraph->CurrentNode();
    if (landing) {
        std::string line = GraphAnnouncer::ComposeFull(landing);
        if (!line.empty() && !quiet)
            Narrator::Say(Narrator::Channel::Focus, line);
        gLastSpoken = landing->Id;
        RefreshLiveBaseline(landing);
        WriteBackFocus(landing);
    }
}

void Attach()
{
    std::optional<GraphState> parked = TakeParkedFocus(gActive, gScreen);
    const bool resumed = parked.has_value();
    gState = resumed ? std::move(*parked) : GraphState{};
    // The parked key is honored as a suggested move so a key that no longer exists (squad card 1
    // filled or emptied under the picker) falls back to its family: the same card's first node.
    if (resumed && gState.CurKey.IsValid() && !gState.NextSuggestedMove.IsValid())
        gState.NextSuggestedMove = gState.CurKey;
    // Back on the Geoscape after an alert, a blade or a flight: the entity the player was on, if
    // the tray still holds it (gGeoFocusKey). The main menu ends the campaign it belonged to.
    if (gActive == &kMainMenuRecipe)
        ForgetGeoFocus();
    if (!resumed && gActive == &kGeoscapeRecipe && !gGeoFocusKey.empty()) {
        gState.NextSuggestedMove = ControlId::Structural(gGeoFocusKey);
        LOG_INFO("MenuNavigator: geoscape attach suggests the last focus \"%s\"",
            gGeoFocusKey.c_str());
    }
    // A landing since the last attach overrides both the focus memory and a parked cursor: the
    // place the Avenger came down is the news, as it was before the memory existed. One outbound
    // call per Geoscape attach. Committed to gGeoAvengerSite only once the attach succeeds, so a
    // retry next poll still sees the landing.
    GeoScanner::AvengerSite landedAt;
    std::string landedKey;
    int seenSite = 0;
    if (gActive == &kGeoscapeRecipe) {
        const GeoScanner::AvengerSite site = GeoScanner::AvengerLocation();
        if (site.ok && site.id != 0) {
            seenSite = site.id;
            if (gGeoAvengerSite != 0 && site.id != gGeoAvengerSite) {
                landedAt = site;
                landedKey = "geoscape/e" + std::to_string(site.id);
                gState.NextSuggestedMove = ControlId::Structural(landedKey);
                LOG_INFO("MenuNavigator: geoscape attach after a landing (site %d -> %d) - "
                         "focus goes to the landing site",
                    gGeoAvengerSite, site.id);
            }
        }
    }
    gLastSpoken = {};
    gLiveBase.clear();
    // ⛔ The focus map is reset HERE, not by each builder. gFocus holds raw widget pointers that
    // are only valid for the render that produced them, and Build() is reached from far more
    // places than this file — KeyGraph::Move, Activate, MoveStop and a dozen others all call
    // Rerender() themselves. Every builder used to open with its own gFocus.clear(), which made
    // the invariant something eighteen functions had to remember; the one that forgot would leak
    // stale FocusTarget::button pointers into the next render's write-back. This lambda is the
    // single entry into Build(), so it is the only place the reset cannot be forgotten.
    gGraph = std::make_unique<KeyGraph>([]() {
        gFocus.clear();
        return gActive->Build();
    }, &gState);
    if (!gGraph->Rerender()) {
        gGraph.reset();
        gAttached = false;
        // The retry next poll must still find the cursor it was coming back for.
        if (resumed)
            gParked.push_back({gActive, gScreen, std::move(gState)});
        return; // screen not actually readable yet — stay detached, poll again
    }
    gAttached = true;
    gFocused = !gActive->ambient;
    if (seenSite)
        gGeoAvengerSite = seenSite;
    if (!landedKey.empty()) {
        // On the landing site's own pin, whose lead already says "Avenger here" and names it, the
        // line only needs to say it arrived; a site the tray holds no pin for is named.
        const GraphNode* cur = gGraph->CurrentNode();
        const bool onSite = cur && cur->Id.StructuralKey == landedKey;
        gGeoLandingLine = onSite || landedAt.name.empty()
            ? std::string(Vocab::ClockArrived)
            : Vocab::Format(Vocab::ClockArrivedAt, landedAt.name);
    }
    if (resumed)
        LOG_INFO("MenuNavigator: resumed parked focus on %s at \"%s\"", gActive->logName,
            gState.CurKey.StructuralKey.c_str());

    // An ambient attach is SILENT and unfocused: it happens the moment a mission's HUD settles,
    // mid-gameplay, and announcing a screen the player did not navigate to would be noise. The
    // player hears it when they ask for it (Tab → AnnounceEntry).
    // ⛔ A re-attach to the screen a GATE just took away is not an arrival. Starting a load gates
    // the UI (a movie, the stack's input block), the navigator detaches, and when the gate lifts
    // with the same menu still up the attach read the screen's name and its landing a second time
    // - the main menu and NEW GAME, once more, as loading began. The player never left the screen,
    // so the cursor is restored and nothing is said. Bounded, so a long cutscene over a menu
    // still announces the return.
    const bool afterNarrative = gActive == &kDifficultyRecipe && gCampaignStartMs
        && GetTickCount64() - gCampaignStartMs < kCampaignStartQuietMs;
    // A shell menu uncovered while a load is in flight: the load list has just popped itself,
    // and the menu is about to be taken away by the map travel. Keyed on the player's own press,
    // never on the loading overlay alone, which nothing proves is down at the boot-time attach. Any other screen but a dialog attaching ends the pending load: a failed or declined
    // load leaves the list up, and the list re-attaches. A dialog does not, because the version
    // and missing-DLC warnings ask before the load, and their "load anyway" pops the list too;
    // nor does the popup recipe, which reads LoadSelectedSlot's own "loading in progress"
    // UIProgressDialogue, up for exactly the window this guards.
    const bool shellMenu = gActive == &kMainMenuRecipe || gActive == &kPauseMenuRecipe;
    const bool loadPending = gLoadStartedMs && GetTickCount64() - gLoadStartedMs < kLoadStartQuietMs;
    const bool duringLoad = shellMenu && loadPending;
    if (!shellMenu && gActive != &kDialogRecipe && gActive != &kPopupRecipe)
        gLoadStartedMs = 0;
    if (duringLoad)
        LOG_INFO("MenuNavigator: %s uncovered while a load is in flight - not announced",
            gActive->logName);
    // The pause menu uncovered by an ACCEPTED dialog is the game leaving (exit to the main menu), not
    // a return: the cursor is restored and nothing is said. Consumed by any attach but a dialog's.
    const bool afterDialogAccept = resumed && gActive == &kPauseMenuRecipe && gDialogAcceptMs
        && GetTickCount64() - gDialogAcceptMs < kDialogAcceptQuietMs;
    if (gActive != &kDialogRecipe)
        gDialogAcceptMs = 0;
    if (afterDialogAccept)
        LOG_INFO("MenuNavigator: pause menu uncovered by an accepted dialog - not announced");
    const bool quiet = (gGateDetachRecipe == gActive && gGateDetachScreen == gScreen
                           && GetTickCount64() - gGateDetachMs < kGateQuietMs)
        || afterNarrative || duringLoad || afterDialogAccept;
    gGateDetachRecipe = nullptr;
    gGateDetachScreen = nullptr;
    if (quiet)
        LOG_INFO("MenuNavigator: re-attached to %s after a gate or a campaign start - not re-announced",
            gActive->logName);
    if (gFocused)
        AnnounceEntry(resumed, quiet);

    // ONE announcement per session about the companion, and this is its moment: the first
    // main-menu attach is after DLC enumeration (so the package is loaded or never will be)
    // and the first time the player is listening to a screen. The greeting at hooks-init is
    // too early — mods enumerate a second after it — and a per-surface "unavailable" only comes
    // on a pressed key, deep in a mission, long after the player concluded the mod was broken.
    // Queued behind the menu's own announcement, never in place of it.
    static bool sCompanionChecked = false;
    if (!sCompanionChecked && gActive == &kMainMenuRecipe) {
        sCompanionChecked = true;
        if (!GameUI::CompanionPackageLoaded()) {
            LOG_WARN("MenuNavigator: companion package not loaded at the first main-menu attach");
            const std::string warning = GameUI::LocalizeString(
                "X2AccessVocab", "CompanionNotLoaded", "X2AccessCompanion");
            if (!warning.empty())
                Narrator::Say(Narrator::Channel::Focus, warning);
            else
                LOG_ERROR("MenuNavigator: localized companion warning unavailable");
        }
    }

    if (gDetachMs) {
        LOG_INFO("MenuNavigator: attached to %s%s (%zu focus targets) — %llu ms after detach",
            gActive->logName, gFocused ? "" : " (ambient, unfocused)", gFocus.size(),
            static_cast<unsigned long long>(GetTickCount64() - gDetachMs));
        gDetachMs = 0;
    } else {
        LOG_INFO("MenuNavigator: attached to %s%s (%zu focus targets)", gActive->logName,
            gFocused ? "" : " (ambient, unfocused)", gFocus.size());
    }
}

// ---- the ambient recipe's focus toggle (Tab / Escape / targeting yield) ----

// Tab into the HUD graph. The rebuild comes first because the graph was last rendered at
// attach (or the previous focus), possibly minutes of gameplay ago — every widget pointer and
// every word in it is suspect until Rerender() replaces them.
void EnterAmbientFocus()
{
    ClearActivationQuiet();
    if (!gGraph || !gGraph->Rerender()) {
        // The screen emptied under the attach (should have detached already; the next tick
        // will). A pressed mode key must not be silent about refusing.
        Narrator::Say(Narrator::Channel::Focus, Vocab::SurfaceUnavailable(gActive->ScreenName().c_str()));
        return;
    }
    gFocused = true;
    // ⛔ The tactical HUD layer always lands on the ability bar's FIRST icon, never on the focus
    // it was left on. The remembered focus survived soldier switches, turns and rebuilds, so the
    // entry landed somewhere different each time, and once on End Turn, where the tester's A
    // ended the turn with two soldiers' actions unspent (live 2026-11-03). The first ability is a
    // stop where A only raises the shot HUD. With no bar, the soldier stop, then any other stop,
    // then a command that is not End Turn; with End Turn the only node there is, no entry at all.
    if (gActive == &kTacticalHudRecipe && gGraph->Current()) {
        auto isEndTurn = [](const GraphNode* n) {
            const std::string& key = n->Id.StructuralKey;
            return key.rfind("thud/cmd/0/", 0) == 0 || key.rfind("thud/cmd/pad/endturn/", 0) == 0;
        };
        const GraphNode* landing = nullptr;
        for (const char* stop : {"abilities", "soldier"}) {
            for (GraphNode* n : gGraph->Current()->Order) {
                if (n->StopKey == stop) {
                    landing = n;
                    break;
                }
            }
            if (landing)
                break;
        }
        for (GraphNode* n : gGraph->Current()->Order) {
            if (landing)
                break;
            if (n->StopKey != "commands")
                landing = n;
        }
        for (GraphNode* n : gGraph->Current()->Order) {
            if (landing)
                break;
            if (!isEndTurn(n))
                landing = n;
        }
        if (!landing) {
            gFocused = false;
            LOG_WARN("MenuNavigator: tactical HUD holds only End Turn - entry refused");
            Narrator::Say(Narrator::Channel::Focus, Vocab::SurfaceUnavailable(gActive->ScreenName().c_str()));
            return;
        }
        // A COPY: Focus re-renders before it looks, which frees the node the id was read from.
        const ControlId id = landing->Id;
        if (!gGraph->Focus(id))
            LOG_WARN("MenuNavigator: tactical HUD entry could not land on its first stop");
    }
    AnnounceEntry();
    LOG_INFO("MenuNavigator: %s focused (HUD mode)", gActive->logName);
}

// Back to the gameplay layer. Silent on a YIELD (the game raised its own UI over the keys; its
// narration speaks next) — spoken on a player exit, because a mode change they asked for must
// answer.
void ExitAmbientFocus(bool silent)
{
    if (!gFocused)
        return;
    gFocused = false;
    ClearActivationQuiet();
    // The recipe's own word for what the arrows drive again — two ambient layers exist now, and
    // "Map" said on the Avenger would name the wrong one.
    if (!silent)
        Narrator::Say(Narrator::Channel::Focus, (gActive && gActive->ambientExitName)
            ? std::string(*gActive->ambientExitName) : std::string(Vocab::TacticalWorldMode));
    LOG_INFO("MenuNavigator: %s unfocused (%s)", gActive ? gActive->logName : "?",
        silent ? "yielded to the game" : "player exit");
}

// The Tab handler. Claimed whenever a mission or the ant farm is active — broader than
// "attached" — so that the handler decides, and a refusal is spoken: a blind player cannot
// otherwise tell "refused" from "broken". The claim's predicate already excludes a focused
// layer (there Tab is the stop cycle), so this only ever ENTERS; Escape leaves.
void OnLayerEnter()
{
    if (!gAttached || !gActive->ambient) {
        // Nothing attached to name, so name the layer the player is standing in: the claim is
        // live in exactly two places, and which one is a flag read away.
        Narrator::Say(Narrator::Channel::Focus, Vocab::SurfaceUnavailable(
            Avenger::IsGridActive() ? Vocab::ScreenAvengerHud : Vocab::ScreenTacticalHud));
        return;
    }
    if (gFocused)
        return;
    // Entering a focus the game would take straight back (the shot HUD is raised — the yield
    // test already says so) would announce a landing and then strip its keys 100 ms later.
    // Refuse up front instead, in the same words as any other unavailable surface.
    if (gActive->YieldFocus && gActive->YieldFocus()) {
        Narrator::Say(Narrator::Channel::Focus, Vocab::SurfaceUnavailable(gActive->ScreenName().c_str()));
        return;
    }
    EnterAmbientFocus();
}

// Inside the post-activation quiet window (gQuietActivated): true while it holds, after putting
// focus back on the activated node if the rebuild has brought it back, or silently adopting the
// fallback landing otherwise so the differ has nothing to speak when the window closes.
bool HoldActivationQuiet()
{
    if (!gQuietUntilMs)
        return false;
    if (GetTickCount64() >= gQuietUntilMs) {
        // Still attached and the pressed node never came back: the player is standing somewhere
        // they were never told about, so the landing is said now (SpeakMove closes the window).
        LOG_INFO("MenuNavigator: activation quiet window closed");
        GraphNode* node = gGraph->CurrentNode();
        if (node && !(node->Id == gQuietActivated)) {
            SpeakMove(nullptr, node, "");
            WriteBackFocus(node);
        }
        ClearActivationQuiet();
        return true;
    }
    if (gGraph->Current() && gGraph->Current()->NodeAt(gQuietActivated)
        && gGraph->Focus(gQuietActivated)) {
        LOG_INFO("MenuNavigator: focus restored to activated \"%s\"",
            gQuietActivated.StructuralKey.c_str());
        gLastSpoken = gQuietActivated;
        ClearActivationQuiet();
        GraphNode* node = gGraph->CurrentNode();
        RefreshLiveBaseline(node);
        WriteBackFocus(node);
        return true;
    }
    if (GraphNode* node = gGraph->CurrentNode()) {
        gLastSpoken = node->Id;
        RefreshLiveBaseline(node);
    }
    return true;
}

// After an adjust/activate that may have changed state: revalidate the screen (the action may
// have closed it), rebuild, and give the synchronous feedback — the fresh StateText when focus
// held still, or a normal landing when the action moved focus.
void SpeakStateAfterChange(const ControlId& activated = {})
{
    if (!gActive) {
        Detach();
        return;
    }
    // ⛔ An activation that pushed a picker (a covert slot, a soldier slot) makes the probe fail
    // while this screen is only COVERED, and the stack walk is blank for the poll the picker is
    // built: the strict detach refused the park there (NS-095, live 2026-11-06).
    if (gActive->Probe() != gScreen) {
        Detach(/*covered*/ true);
        return;
    }
    if (!gGraph->Rerender()) {
        Detach();
        return;
    }
    GraphNode* node = gGraph->CurrentNode();
    if (!node)
        return;
    // The activation rebuilt the screen out from under the pressed node (the Avenger HUD hiding
    // its shortcut bar while the room opens): the fallback landing is not news, so stay quiet
    // rather than read whatever the kernel parked focus on.
    if (activated.IsValid() && gActive->quietActivationPrefix
        && activated.StructuralKey.rfind(gActive->quietActivationPrefix, 0) == 0
        && !(node->Id == activated) && !gGraph->Current()->NodeAt(activated)) {
        LOG_INFO("MenuNavigator: \"%s\" left the render on activation; quiet landing on \"%s\"",
            activated.StructuralKey.c_str(), node->Id.StructuralKey.c_str());
        gQuietActivated = activated;
        gQuietUntilMs = GetTickCount64() + kActivationQuietMs;
        gLastSpoken = node->Id;
        RefreshLiveBaseline(node);
        return;
    }
    if (!(node->Id == gLastSpoken)) {
        GraphNode* from = gGraph->Current()->NodeAt(gLastSpoken);
        SpeakMove(from, node, "");
        WriteBackFocus(node);
        return;
    }
    if (node->Vtable.StateText) {
        std::string line = node->Vtable.StateText();
        if (!line.empty())
            Narrator::Say(Narrator::Channel::Focus, line);
    }
    RefreshLiveBaseline(node);
}

// ---- the recipe roster: PROBE ORDER, topmost screen first ----
//
// ⛔ This array literal IS the rule. OnTick below walks it as a first-match linear scan, so the
// order decides which recipe wins on a stacked screen, and it is written out in one place for
// exactly that reason. Do NOT replace it with a registry, a vector the recipe TUs push into or
// a linker-section trick now that the recipes live in four files: cross-TU static
// initialization order is unspecified, so a self-registering roster would order itself by LINK
// order and attach to the wrong screen non-deterministically. The screen it would get wrong
// first is a modal — which is a player answering a dialog blind.
//
// What the order is earning, top to bottom:
//  · The dialog leads: it never takes stack focus, so the screen it covers still probes ready.
//  · Anything that can overlay squad select — a dialog, the pause menu — has to resolve before
//    it, or the layer would attach to the screen underneath.
//  · Settings stacks on the shell, so the shell is last.
// Each recipe's own definition in src/recipes/ carries the rest of its ordering argument.
const Recipe* const kRecipes[] = {&kDialogRecipe, &kPopupRecipe, &kReconnectRecipe,
    // My2K: pushed over the main menu (the legal documents on a first launch, the account link
    // from the shell's My2K button), raising only dialogs and the text-entry dialog above itself —
    // so above every shell screen and below the dialog. It never shares a stack with the strategy
    // screens that follow.
    &kMy2KRecipe, &kEndGameRecipe,
    &kMemorialDetailsRecipe, &kResearchReportRecipe,
    // The rewards recap beside the research deck it follows: the last modal of the post-mission
    // chain, sequential with the deck and never stacked with it.
    &kResearchUnlockedRecipe, &kRewardsRecapRecipe,
    &kNarrativeRecipe, &kIronManRecipe,
    // Mod Config Menu: pushed OVER the settings screen by the button it injects there, so
    // topmost-first puts it ahead of settings (the soundtrack picker on the next line never
    // shares a stack with it, so sitting ahead of that too costs nothing).
    &kModConfigRecipe,
    // The controller map: a modal pushed over the pause menu (and over the shell's settings path), raising
    // nothing above itself but dialogs, so it sits ahead of both screens it covers.
    &kControllerMapRecipe,
    &kSoundtrackRecipe, &kOptionsRecipe, &kDifficultyRecipe, &kSaveLoadRecipe, &kPauseMenuRecipe,
    // The photo review: pushed over the Avenger room or the photobooth, raising only its delete
    // confirmation (a dialog, listed first); it shares a stack with none of the screens below.
    &kPhotoReviewRecipe,
    // The recruit list: pushed over the Armory room, raising only its own dialog (listed first).
    &kRecruitsRecipe,
    // The upgrade picker beside the facility picker: both are pushed over the room or the grid
    // they were opened from and raise only dialogs above themselves.
    &kPersonnelRecipe, &kChooseFacilityRecipe, &kChooseUpgradeRecipe, &kPromotionRecipe,
    // The bond confirmation is pushed OVER the bond screen (and over the bond alert and the
    // Training Center's slot dialog, both listed above); the bond screen is pushed over squad
    // select, after action and the armory, all listed below. Neither raises anything but dialogs
    // and the photobooth.
    &kBondConfirmRecipe, &kBondScreenRecipe,
    // The strip-equipment menu: pushed over the loadout and over squad select (both below), and
    // raising only its confirm dialogs above itself.
    &kManageEquipmentRecipe,
    &kArmoryLoadoutRecipe,
    // Weapon upgrades (and the pattern picker pushed over them): opened from the hub below, and
    // pushing only the rename dialog and confirm dialogs, both listed earlier.
    &kWeaponUpgradeRecipe,
    // Soldier customization, one recipe for the family: the category menu is pushed over the hub
    // (below) or the character pool (near the end), each category screen over the menu and the
    // picker over that — the probe takes the TOPMOST of the family, so their relative order needs
    // no entry here. It raises the name-edit dialog (no recipe; the observer) and dialogs.
    &kCustomizeRecipe,
    // The armory hub: under every screen it opens (all listed above), over the Armory room.
    &kArmoryMenuRecipe,
    // Below BOTH screens it opens: a slot asking for a soldier pushes UIPersonnel_CovertAction,
    // and the EDIT verb pushes UIArmory_Loadout. Above the Resistance Ring it was pushed over.
    &kCovertActionsRecipe,
    // The action's RESULT screen: over the geoscape, under the reward popups its Continue raises
    // (the popup recipe, listed first), never stacked with the picker.
    &kCovertReportRecipe,
    // Its own modal: raised OVER the Resistance Report and over the Ring, and it pushes only
    // dialogs and alerts (both above it here), so nothing it opens competes with it.
    &kStrategyPolicyRecipe,
    &kSquadSelectRecipe,
    // The post-mission walk-up. Everything it pushes — the promotion screens, dialogs, popups,
    // the pause menu — resolves above it; squad select is its pre-mission twin and the two are
    // never on the stack at once, so their relative order is free.
    &kAfterActionRecipe,
    // The trading post: pushed over the black market's entry menu (listed below), and never on
    // the stack beside the Buy side — the menu opens one or the other — so its place against
    // the commodity recipe is free. Only dialogs stack over it.
    &kBlackMarketSellRecipe,
    &kCommodityRecipe,
    // The black market's entry menu: UNDER both of its own screens — the trading post and the Buy
    // side, both above — and over the geoscape the POI opened it from.
    &kBlackMarketRecipe,
    // The mission blade: below every modal that pushes over it (dialogs, alerts, the sitrep
    // detail popup — all listed above), above the geoscape tray it covers.
    &kMissionBladeRecipe,
    // The Skyranger-arrived prompt: the blade's sequel, pushed over the geoscape when the flight
    // ends and never on the stack with the blade (the blade closed when the squad launched). It
    // raises nothing but the recall narrative, so only the modals listed first can cover it.
    &kSkyrangerArrivesRecipe,
    // The Chosen dossier: pushed over the geoscape (its HUD button and the map's own handler)
    // and over an alert's Chosen panel — the popup recipe's topmost-only probe stands down for
    // it there — and it raises nothing above itself.
    &kChosenInfoRecipe,
    // The monthly report and its Chosen page: sequential, never stacked (the report's own
    // CloseScreen pushes the Chosen page), both over the geoscape, and the Chosen page raises
    // only the level-up popups — resolved by the popup recipe above.
    &kChosenEventsRecipe, &kResistanceReportRecipe,
    // The Avenger Report: pushed over the Commander's Quarters (the room recipe, next), raising
    // only dialogs above itself; Enter on a row leaves it for the chosen room.
    &kFacilitySummaryRecipe,
    &kRoomBuildRecipe, &kRoomRecipe, &kGeoscapeRecipe,
    // The mission bookends, ABOVE the ambient tactical recipe they are pushed over. Sequential
    // with each other (the Chosen screen pops itself before pushing the summary), so their
    // relative order is free; below every modal a mission can still raise, all listed earlier.
    &kChosenSummaryRecipe, &kMissionSummaryRecipe,
    // The loot receipt and the soldier sheet: the same band, for the same reason — pushed over the
    // HUD, raising only the pause menu (listed earlier), and never on the stack with each other or
    // with the bookends.
    &kLootRecipe, &kCharInfoRecipe,
    // The Tactical Legacy Pack's mission-side modals: the same band, for the same reason — each is
    // pushed over the HUD and popped before the next (docs/tle-mission-recon.md §1). The squad
    // review pushes the soldier loadout popup over itself, so that recipe leads the band; it is
    // also the popup the Legacy Operations menu opens, and the shell band below needs no second
    // entry for it (a probe answers by class, wherever it is listed).
    &kUnitStatsRecipe,
    &kScoringDialogRecipe, &kLadderUpgradeRecipe, &kLadderSoldiersRecipe,
    &kLadderMedalProgressRecipe, &kLadderMedalRecipe, &kLadderEndRecipe,
    &kChallengePostRecipe, &kChallengeEventRecipe,
    // The ambient Avenger recipe — the ant farm's Tab layer. Below every screen that stacks over
    // the grid (dialogs, popups, the pickers, the rooms, the geoscape — all of which make the
    // grid not-current, which is its probe's whole test), and it can never contend with the
    // tactical recipe: no stack holds a UIFacilityGrid and a UITacticalHUD at once.
    &kAvengerHudRecipe,
    // The ambient tactical recipe. Below every overlay a mission can raise (dialog, popup,
    // pause menu — all resolve above), and it can never contend with the strategy screens:
    // its probe requires a tactical gate no strategy stack can satisfy.
    &kTacticalHudRecipe,
    // The character pool's import / export picker is pushed over the pool, and the pool over the
    // shell; both raise only dialogs, the text-entry dialog and the customization family (all
    // listed above).
    &kPoolFilesRecipe, &kCharacterPoolRecipe,
    // The Tactical Legacy Pack's Legacy Operations branch, topmost first: the difficulty page
    // is pushed over the Legacy Operations menu (and pushes nothing but dialogs, listed first);
    // the menu is pushed over the hub; the hub over the shell. The soldier loadout popup the
    // menu opens is listed in the mission band above.
    &kLadderDifficultyRecipe, &kLadderMenuRecipe,
    // The Challenge Archives: pushed over the hub, raising only the LOADING progress dialog
    // above itself (the popup recipe's, listed first); Enter runs the map command directly.
    &kChallengeMenuRecipe,
    // Skirmish Mode: one screen for all its states, pushed over the hub, raising only its
    // three confirm dialogs above itself; Enter on its base menu opens the map directly.
    &kSkirmishRecipe,
    &kTLEHubRecipe, &kMainMenuRecipe};
static_assert(sizeof(kRecipes) / sizeof(kRecipes[0]) == Recipes::kRecipeCount,
    "a recipe was declared in recipes.h and not listed above — it would never be probed");

// ---- key handlers (game thread, via the arbiter's drain) ----

void OnArrow(GraphDir dir)
{
    if (!gGraph)
        return;
    // Any tray input hands A back to the tray, moved or not: an arrow at the edge is still the
    // player turning to the tray, and A must always have a way back to it.
    GeoScanner::DisarmRing();
    // Spec §7.2 evaluation order: a focused adjustable control adjusts on Left/Right before
    // any navigation (settings sliders, spinners, dropdowns).
    if (dir == GraphDir::Left || dir == GraphDir::Right) {
        if (gGraph->TryAdjust(dir == GraphDir::Right ? 1 : -1, /*large*/ false)) {
            SpeakStateAfterChange();
            return;
        }
    }
    MoveResult r = gGraph->Move(dir);
    // ⛔ The HUD layer's stops are rows (abilities, commands, targets), and a row has Left/Right
    // transitions and no Up/Down, so the d-pad's vertical half was a silent edge there. On a
    // controller the pad has no other use for it in this layer (RB / LB change stop), so an
    // Up/Down that finds nothing steps the row the way Left/Right do. Controller mode only: the
    // keyboard HUD layer in mouse mode keeps its silent edge, as it always has.
    if (!r.Moved && gActive == &kTacticalHudRecipe && KeyboardGate::ControllerMode()
        && (dir == GraphDir::Up || dir == GraphDir::Down)) {
        // Only on a stop that is a single row: no node of it has a vertical transition.
        bool singleRow = false;
        if (const GraphNode* cur = gGraph->CurrentNode(); cur && gGraph->Current()) {
            singleRow = true;
            for (GraphNode* n : gGraph->Current()->Order)
                if (n->StopKey == cur->StopKey
                    && (n->GetTransition(GraphDir::Up) || n->GetTransition(GraphDir::Down)))
                    singleRow = false;
        }
        if (singleRow)
            r = gGraph->Move(dir == GraphDir::Down ? GraphDir::Right : GraphDir::Left);
    }
    if (r.Moved) {
        WriteBackFocus(r.To);
        // The native scroll cue lives only in the game's own key handler — the path our
        // claims swallow — so successful moves plumb it explicitly (write-back is silent).
        GameUI::PlayNavSound();
        GeoScanner::DisarmRing(); // a player move
        SpeakMove(r.From, r.To, r.TransitionLabel);
    }
    // Not moved (edge) — consumed silently; the layer's refusals are silent. The claim still
    // swallowed the chord, so the game's own navigation never runs in parallel (spec A1).
}

// The kernel's adjust verb on keys of its own. Left/Right already adjust a focused slider or
// spinner (OnArrow tries that first), but inside a GraphSheet the arrows are column travel and
// cannot be both — so an adjustable ROW (the trading post's sell quantity) needs a chord that
// means nothing else. Silent on a node with no OnAdjust: the layer's refusals are silent.
void OnAdjustKey(int sign)
{
    if (!gGraph)
        return;
    if (gGraph->TryAdjust(sign, /*large*/ false))
        SpeakStateAfterChange();
}

void OnEdgeJump(GraphDir dir)
{
    if (!gGraph)
        return;
    GeoScanner::DisarmRing(); // a tray input, moved or not
    MoveResult r = gGraph->MoveToEdge(dir);
    if (r.Moved) {
        WriteBackFocus(r.To);
        GameUI::PlayNavSound();
        GeoScanner::DisarmRing(); // a player move
        SpeakMove(r.From, r.To, "");
    }
}

void OnStop(int dir, const char* skipStop = "")
{
    if (!gGraph)
        return;
    GeoScanner::DisarmRing(); // a tray input, moved or not
    MoveResult r = gGraph->MoveStop(dir, /*wrap*/ true, skipStop);
    if (r.Moved) {
        WriteBackFocus(r.To);
        GameUI::PlayNavSound();
        GeoScanner::DisarmRing(); // a player move
        SpeakMove(r.From, r.To, r.TransitionLabel);
    }
}

void OnTooltipKey()
{
    if (!gGraph)
        return;
    gGraph->Tooltip(); // the node's action owns the speech; no handler → silent refusal
}

void OnSecondaryKey()
{
    if (!gGraph)
        return;
    gSecondarySelfSpoke = false;
    if (gGraph->Secondary() && !gSecondarySelfSpoke)
        SpeakStateAfterChange();
}

// The game's own tab-cycle shortcut on the settings screen (PageUp/PageDown), kept because it
// beats Tab+arrows for a five-tab strip. SetSelectedTab wraps out-of-range itself.
void OnTabPage(int dir)
{
    if (!gGraph || gActive != &kOptionsRecipe)
        return;
    GameUI::SetOptionsTab(gScreen, GameUI::GetOptionsTab(gScreen) + dir);
    int now = GameUI::GetOptionsTab(gScreen);
    // The row list was just rebuilt; reconcile now rather than on the next differ tick.
    if (!gGraph->Rerender()) {
        Detach();
        return;
    }
    GraphNode* node = gGraph->CurrentNode();
    if (node && !(node->Id == gLastSpoken)) {
        // The rebuild took the focused row with it: the full-path landing already reads the
        // new tab (the row's context parent), so one utterance covers both.
        WriteBackFocus(node);
        SpeakMove(nullptr, node, "");
    } else {
        // Focus held (a tab node, or a row both tabs share) — name the new tab explicitly.
        std::string name = GameUI::GetOptionsTabName(gScreen, now);
        Narrator::Say(Narrator::Channel::Focus, name.empty() ? Vocab::TabFallback(now) : name);
        if (node)
            RefreshLiveBaseline(node); // new tab under the same id — don't let the watch re-announce
    }
}

// NS-125: the pad's RB / LB on Engineering's Build Items. The recipe sends the game's own bumper
// code and says where the list landed; this puts OUR focus on that first row (the game reselects
// it in PopulateData), then says the new category and the row. At an end the game does nothing
// and so do we, silently, like the list's own edge.
void OnCommodityTabPad(bool next)
{
    if (!gGraph || gActive != &kCommodityRecipe)
        return;
    std::string tabName;
    const int first = Recipes::CommodityTabPadStep(next, tabName);
    if (first == -2)
        return;
    GameUI::PlayNavSound();
    if (!gGraph->Rerender()) {
        Detach();
        return;
    }
    const std::string landing = first >= 0 ? "commodity/row/" + std::to_string(first) : "commodity/empty";
    GraphNode* node = nullptr;
    if (gGraph->Focus(ControlId::Structural(landing)))
        node = gGraph->CurrentNode();
    if (!tabName.empty())
        Narrator::Say(Narrator::Channel::Focus, tabName);
    if (node) {
        WriteBackFocus(node);
        SpeakMove(nullptr, node, "");
    }
}

} // namespace

// The one key handler the recipes themselves name: every activatable node's action is this
// function, so it belongs to the Recipes namespace rather than to this file's anonymous one.
// Defined here, after the state machine it drives; declared in recipe_context.h.
namespace Recipes {

void OnActivate()
{
    if (!gGraph)
        return;
    // ⛔ On the Geoscape, A belongs to the ring while the ring is the last thing the player used.
    // The ring never moves the tray's focus, so the tray's own activate would act on the pin the
    // tray happened to be parked on - the Avenger flew to Reaper HQ after the ring said Western
    // U.S. - and with the tray empty or parked on a label it did nothing at all. The game's own
    // answer to A on a place is the companion's (docs/surfaces/strategy.md, "Region actions").
    if (gActive == &kGeoscapeRecipe && GeoScanner::RingArmed()) {
        GeoScanner::ActivateRingSelection();
        return;
    }
    gAmbientExitRequested = false;
    ClearActivationQuiet(); // a second press is the player acting, not the rebuild
    const GraphNode* pressed = gGraph->CurrentNode();
    const ControlId pressedId = pressed ? pressed->Id : ControlId{};
    const bool activated = gGraph->Activate();
    if (gAmbientExitRequested) {
        gAmbientExitRequested = false;
        if (gActive && gActive->ambient && gFocused) {
            // Forget the focus too: a layer re-entered on the control that was just pressed
            // would put the next accept press on it (End Turn ended a second turn this way).
            gState = GraphState{};
            ExitAmbientFocus(/*silent*/ false);
        }
        return;
    }
    if (activated) {
        SpeakStateAfterChange(pressedId);
        return;
    }
    // No handler: point the player at the first thing that has one (never activate it — the
    // player presses again). A blind player cannot see that a buttons stop exists. Ambient
    // recipes are exempt: the tactical HUD layers hold labels by design, and Enter there
    // jumping to Abilities would be a surprise rather than a pointer. No node anywhere with a
    // handler → silent, as before (spec §3.4).
    if (!gActive || gActive->ambient)
        return;
    MoveResult r = gGraph->MoveToFirstActivatable();
    if (r.Moved) {
        WriteBackFocus(r.To);
        GameUI::PlayNavSound();
        GeoScanner::DisarmRing(); // a player move
        SpeakMove(r.From, r.To, r.TransitionLabel);
    }
}

void RequestAmbientExit()
{
    gAmbientExitRequested = true;
}

void NoteDialogAccepted()
{
    gDialogAcceptMs = GetTickCount64();
}

void NoteLoadStarted()
{
    gLoadStartedMs = GetTickCount64();
    ForgetGeoFocus(); // another save's ObjectIDs name other things
    LOG_INFO("MenuNavigator: load requested from the save list - shell menus attach quietly");
}

} // namespace Recipes

void Init()
{
    using namespace InputArbiter;

    // Announcer host hooks — installed once (spec §6.3).
    GraphAnnouncer::PositionText = [](int index, int count) { return Vocab::Position(index, count); };

    // Speak the selected part only on TABS: which tab is open is real state, distinct from
    // where focus stands. Everywhere else focus write-back keeps the game's selection in sync,
    // so the word would just echo every landing. The muted nodes still declare the part: a
    // non-empty selected part is what stop landings and reconciliation resolve to (Tab returns
    // to the current tab / the game-selected row).
    GraphAnnouncer::PartFilter = [](const ControlType* type, const NodeAnnouncement& part) {
        if (part.Kind != AnnouncementKinds::Selected)
            return true;
        return type == &TabType();
    };

    // ⛔ Attached is NOT the claims' gate any more — FOCUSED is. For every menu recipe the two
    // are the same bit; the ambient tactical recipe spends most of a mission attached with the
    // claims off, which is the whole point of the split (the tile cursor keeps the arrows).
    auto attached = []() { return gAttached && gFocused; };
    auto optionsAttached = []() { return gAttached && gFocused && gActive == &kOptionsRecipe; };

    // ⛔ THE GEOSCAPE KEEPS SPACE, and Space alone.
    //
    // UIStrategyMap.OnUnrealCommand maps BOTH Enter and Space to ToggleScan(), which is the only
    // keyboard route to scanning there is. Taking BOTH would have removed scanning outright — so
    // one of the pair stays the game's, permanently, and Space is the one with nothing else to
    // do. (Its usual job here, reading the focused control's tooltip, is a courtesy; the tray's
    // words are already in the focus readout.)
    //
    // ✅ ENTER IS OURS, because the tray now has something for it that the game does not: a
    // keyboard route to AttemptSelectionCheckInterruption — send the Avenger there, make contact,
    // build the outpost. Vanilla reaches that ONLY through FXS_BUTTON_A, the controller accept
    // button, which no key on a mouse+keyboard setup produces. Leaving Enter to ToggleScan made
    // it a dead key on every tray stop where the Avenger is not already parked, which is most of
    // them. Space still scans, so nothing was traded away to get it.
    //
    // ✅ TAB IS OURS, earned by the HUD stop — Dark Events, Chosen Info, Resistance Orders and
    // the ResNet toggle, all drawn on screen and reachable by no key in the game. ⛔ NOT by the
    // world ring or the ';' status block: those are AIDS, enumerating regions and continents no
    // sighted player can read off the globe, so by the stop-list parity rule they live on
    // PageUp/PageDown and ';' and stay OUT of the Tab cycle. And Tab's own case label falls
    // through into FXS_KEY_ESCAPE's body inside `if(`notdefined(FINAL_RELEASE)), a debug
    // convenience, so Escape already carries the action it looked like it owned.
    //
    // The general test, which the Enter and Tab rulings each failed once before landing: a key is
    // takeable when the ACTION behind it survives losing it AND the layer has parity-legitimate
    // work for it. Space fails the first — ToggleScan has no other key once Enter is spent.
    auto attachedNotGeoscape
        = []() { return gAttached && gFocused && gActive != &kGeoscapeRecipe; };
    auto onDown = [](void (*fn)()) {
        return [fn](const KeyEvent& e) {
            if (e.down)
                fn();
        };
    };

    RegisterClaim({VK_UP, ModNone, attached,
        [](const KeyEvent& e) { if (e.down) OnArrow(GraphDir::Up); }, "menu: up"});
    RegisterClaim({VK_DOWN, ModNone, attached,
        [](const KeyEvent& e) { if (e.down) OnArrow(GraphDir::Down); }, "menu: down"});
    // Left/Right are claimed too — not because a vertical menu uses them, but because the
    // layer owns the whole navigation model while attached (spec A1): unclaimed, they reach
    // the game's own keyboard nav and its selection diverges from ours.
    RegisterClaim({VK_LEFT, ModNone, attached,
        [](const KeyEvent& e) { if (e.down) OnArrow(GraphDir::Left); }, "menu: left"});
    RegisterClaim({VK_RIGHT, ModNone, attached,
        [](const KeyEvent& e) { if (e.down) OnArrow(GraphDir::Right); }, "menu: right"});
    // ⛔ HOME GOES TO THE GEOSCAPE RING, not to the edge jump. The ring's sort origin is the only
    // cursor the globe has for a mouse+keyboard player — pin selection by proximity is per-frame
    // and `ISCONTROLLERACTIVE-gated — so Home there means "measure everything from what I just
    // heard" (see geo_scanner.cpp). Jump-to-first on a five-icon strip is a convenience; a place
    // to stand on a world map is not. End keeps the edge jump on every screen, this one included.
    RegisterClaim({VK_HOME, ModNone, attachedNotGeoscape, onDown([]() { OnEdgeJump(GraphDir::Up); }),
        "menu: home"});
    RegisterClaim({VK_END, ModNone, attached, onDown([]() { OnEdgeJump(GraphDir::Down); }),
        "menu: end"});
    // NS-041: the photo review's LB / RB are the game's own previous / next photo. The screen is one
    // stop, so the stop keys have nothing to do there and the pad's synthetic Tab / Shift+Tab are
    // handed to it instead (controller mode, synthetic only: the keyboard's Tab stays the stop
    // key). Registered BEFORE the generic stop claims, since the first matching claim wins.
    auto photoPad = []() {
        return gAttached && gFocused && gActive == &kPhotoReviewRecipe
            && KeyboardGate::ControllerMode() && InputArbiter::InjectingSynthetic();
    };
    RegisterClaim({VK_TAB, ModNone, photoPad,
        [](const KeyEvent& e) { if (e.down && !e.repeat) Recipes::PhotoReviewPadBumper(true); },
        "photo review: pad RB (next photo)"});
    RegisterClaim({VK_TAB, ModShift, photoPad,
        [](const KeyEvent& e) { if (e.down && !e.repeat) Recipes::PhotoReviewPadBumper(false); },
        "photo review: pad LB (previous photo)"});
    // NS-125: Build Items takes the same right stick (the researchPad gate further down covers it) and its bumpers are
    // the game's own category change. Registered BEFORE the generic stop claims, the first matching
    // claim wins (round 27: registered after them, RB / LB stepped stops). Pad only (synthetic Tab / Shift+Tab in controller mode): the keyboard keeps Tab.
    auto buildItemsPad = []() {
        return gAttached && gFocused && gActive == &kCommodityRecipe
            && Recipes::CommodityBuildItemsPadActive() && KeyboardGate::ControllerMode()
            && InputArbiter::InjectingSynthetic();
    };
    RegisterClaim({VK_TAB, ModNone, buildItemsPad,
        [](const KeyEvent& e) { if (e.down && !e.repeat) OnCommodityTabPad(true); },
        "build items: pad RB (next category)"});
    RegisterClaim({VK_TAB, ModShift, buildItemsPad,
        [](const KeyEvent& e) { if (e.down && !e.repeat) OnCommodityTabPad(false); },
        "build items: pad LB (previous category)"});
    // NS-124: on the research list the pad's RB / LB go list <-> resources, stepping over the details
    // stop (the right stick reads the details, NS-121). Pad only; the keyboard's Tab keeps all three
    // stops, and standing on the details stop (reached by Tab) steps on normally. Registered before
    // the generic claims, the first matching claim wins.
    auto researchBumpers = []() {
        return gAttached && gFocused && gActive == &kCommodityRecipe
            && Recipes::CommodityResearchPadActive() && KeyboardGate::ControllerMode()
            && InputArbiter::InjectingSynthetic();
    };
    RegisterClaim({VK_TAB, ModNone, researchBumpers, onDown([]() { OnStop(1, "details"); }),
        "research: pad RB (next stop, skips details)"});
    RegisterClaim({VK_TAB, ModShift, researchBumpers, onDown([]() { OnStop(-1, "details"); }),
        "research: pad LB (previous stop, skips details)"});
    RegisterClaim({VK_TAB, ModNone, attached, onDown([]() { OnStop(1); }), "menu: next stop"});
    RegisterClaim({VK_TAB, ModShift, attached, onDown([]() { OnStop(-1); }), "menu: previous stop"});
    RegisterClaim({VK_RETURN, ModNone, attached,
        [](const KeyEvent& e) { if (e.down && !e.repeat) OnActivate(); }, "menu: activate"});
    // Claim Backspace only where the focused node offers a secondary action. Else the game's
    // own Backspace still reaches screens such as save/load and text entry. CurrentNode reads
    // the already-built graph; activeWhen must not rebuild it inside the window procedure.
    auto secondaryAvailable = []() {
        // Backspace is the field's own while a text box is up: a claim here would swallow it
        // from the save-name box and run the focused row's action instead.
        if (!gAttached || !gFocused || !gGraph || TextInput::IsActive())
            return false;
        const GraphNode* node = gGraph->CurrentNode();
        return node && static_cast<bool>(node->Vtable.OnSecondary);
    };
    RegisterClaim({VK_BACK, ModNone, secondaryAvailable,
        [](const KeyEvent& e) { if (e.down && !e.repeat) OnSecondaryKey(); },
        "menu: secondary action"});
    // Space reads the focused control's tooltip — the hover description sighted players get.
    // Claimed either way, so it can't reach the game's own handler and double-act on the
    // focus our write-back keeps in sync. No tooltip → silent (the layer's refusals are
    // silent).
    RegisterClaim({VK_SPACE, ModNone, attachedNotGeoscape,
        [](const KeyEvent& e) { if (e.down && !e.repeat) OnTooltipKey(); }, "menu: tooltip"});
    // On the Geoscape the KEYBOARD's Space is the game's scan toggle and stays the game's; the
    // pad's Y arrives as a synthetic Space that only mod claims can run, so it did nothing on the
    // tray while the menu help promised "Y reads the details". Taken for the synthetic route only.
    // While the ring is armed, A acts on the ring's selection, so Y reads that selection too.
    RegisterClaim({VK_SPACE, ModNone,
        []() {
            return InputArbiter::InjectingSynthetic() && gAttached && gFocused
                && gActive == &kGeoscapeRecipe;
        },
        [](const KeyEvent& e) {
            if (!e.down || e.repeat)
                return;
            if (GeoScanner::RingArmed())
                GeoScanner::RepeatRingSelection();
            else
                OnTooltipKey();
        },
        "geoscape: pad details"});
    RegisterClaim({VK_PRIOR, ModNone, optionsAttached, onDown([]() { OnTabPage(-1); }),
        "settings: previous tab"});
    RegisterClaim({VK_NEXT, ModNone, optionsAttached, onDown([]() { OnTabPage(1); }),
        "settings: next tab"});
    // NS-110: squad select's LT / RT are the game's Manage Equipment and Boost Soldier. The Menu
    // layer hides both triggers from the game and sends them as PageUp (LT, on release) and
    // PageDown (RT), so the game's own command is forwarded from the claim. Pad only: the synthetic
    // key, never a keyboard PageUp. Keyboard and mouse mode leave both keys alone.
    auto squadPad = []() {
        return gAttached && gFocused && gActive == &kSquadSelectRecipe
            && KeyboardGate::ControllerMode() && InputArbiter::InjectingSynthetic();
    };
    RegisterClaim({VK_PRIOR, ModNone, squadPad,
        [](const KeyEvent& e) { if (e.down && !e.repeat) Recipes::SquadSelectPadTrigger(false); },
        "squad select: pad LT (Manage Equipment)"});
    RegisterClaim({VK_NEXT, ModNone, squadPad,
        [](const KeyEvent& e) { if (e.down && !e.repeat) Recipes::SquadSelectPadTrigger(true); },
        "squad select: pad RT (Boost Soldier)"});
    // NS-121: on the Labs research list the pad's right stick, Down / Up (the Menu layer sends them as
    // Ctrl+PageDown / Ctrl+PageUp, with repeat), steps through the selected project's details
    // without moving focus. Pad only, like the squad select claims above: the synthetic key in
    // controller mode, so the keyboard's Ctrl+PageDown stays the game's. Right / Left (bare
    // PageDown / PageUp) and the triggers are NOT claimed here. Research lists only: the flag is
    // published by the commodity recipe's Build and is false on every other commodity screen.
    auto researchPad = []() {
        return gAttached && gFocused && gActive == &kCommodityRecipe
            && Recipes::CommodityPadDetailsActive() && KeyboardGate::ControllerMode()
            && InputArbiter::InjectingSynthetic();
    };
    RegisterClaim({VK_NEXT, ModCtrl, researchPad,
        [](const KeyEvent& e) { if (e.down) Recipes::CommodityResearchPadStep(1); },
        "research: pad right stick down (next detail line)"});
    RegisterClaim({VK_PRIOR, ModCtrl, researchPad,
        [](const KeyEvent& e) { if (e.down) Recipes::CommodityResearchPadStep(-1); },
        "research: pad right stick up (previous detail line)"});
    // Plus and minus adjust the focused control — the kernel's TryAdjust on keys of its own.
    // Left/Right already do this for a slider or a spinner, but inside a GraphSheet the arrows
    // are column travel and cannot be both, and the trading post's sell quantity is a table row
    // that adjusts. The main-row keys and the numpad both, plus Shift on '=' because that is
    // where '+' lives. Budget (docs/input-map.md): '=' and '-' carry no binding in any input
    // section; numpad Add and Subtract are SpeedUpGame / SlowDownGame in the TACTICAL block
    // only, which a menu recipe focused mid-mission swallows for exactly as long as it holds the
    // keyboard — the same deal every claim here makes — and leniency leaves both at Ctrl+numpad.
    RegisterClaim({VK_OEM_PLUS, ModNone, attached, onDown([]() { OnAdjustKey(1); }),
        "menu: adjust up (+)"});
    RegisterClaim({VK_OEM_PLUS, ModShift, attached, onDown([]() { OnAdjustKey(1); }),
        "menu: adjust up (Shift+=)"});
    RegisterClaim({VK_ADD, ModNone, attached, onDown([]() { OnAdjustKey(1); }),
        "menu: adjust up (numpad +)"});
    RegisterClaim({VK_OEM_MINUS, ModNone, attached, onDown([]() { OnAdjustKey(-1); }),
        "menu: adjust down (-)"});
    RegisterClaim({VK_SUBTRACT, ModNone, attached, onDown([]() { OnAdjustKey(-1); }),
        "menu: adjust down (numpad -)"});

    // ---- the ambient layers' own key ----
    //
    // Bare Tab enters the HUD graph — on a mission and on the Avenger's ant farm alike. Tab is
    // DEAD in the game under X2Access: the companion's Config/XComInput.ini moves the game's
    // next-unit command off Tab onto E (and previous-unit off LeftShift onto Q) in both input
    // sections, so the vanilla forwarder no longer exists and claiming the key displaces
    // nothing. Claimed on MISSION ACTIVE / GRID ACTIVE rather than on attached, so that a press
    // while the layer cannot be entered is REFUSED aloud — a blind player cannot otherwise tell
    // "refused" from "broken" — and only while the layer is NOT already focused: focused, Tab is
    // the stop cycle (the `attached` claim above), and the two predicates are disjoint by
    // construction. Escape is the way back out. IsMissionActive and IsGridActive are plain
    // flags published from a tick, which is what a predicate evaluated inside the window
    // procedure is allowed to read.
    auto layerUnfocused = []() {
        return (TacticalHUD::IsMissionActive() || Avenger::IsGridActive())
            && !(gAttached && gFocused);
    };
    // No auto-repeat: a held key re-entering the layer would re-announce the landing.
    RegisterClaim({VK_TAB, ModNone, layerUnfocused,
        [](const KeyEvent& e) { if (e.down && !e.repeat) OnLayerEnter(); },
        "HUD layer: enter (tactical and Avenger)"});

    // Escape backs out of the HUD graph to the gameplay layer. Only while an ambient recipe is
    // focused — on every menu recipe Escape stays the game's own close key, unclaimed.
    auto ambientFocused = []() { return gAttached && gFocused && gActive->ambient; };
    RegisterClaim({VK_ESCAPE, ModNone, ambientFocused,
        [](const KeyEvent& e) { if (e.down && !e.repeat) ExitAmbientFocus(/*silent*/ false); },
        "HUD layer: leave"});

    LOG_INFO("MenuNavigator: initialized (%zu screen recipes)",
        sizeof(kRecipes) / sizeof(kRecipes[0]));
}

void OnTick()
{
    // The Tick event fires for every actor; throttle real work to the poll cadence. Key
    // handlers run from the arbiter's drain regardless — this pump only owns attach/detach
    // and the differ (spec A2 cadence carve-out: ~100 ms idle rebuild).
    uint64_t now = GetTickCount64();
    if (now - gLastPollMs < kPollIntervalMs)
        return;
    gLastPollMs = now;

    try {
        Vocab::LoadFromGame();
        Vocab::AnnounceStartup();
        if (!gParked.empty())
            PruneParkedFocus();
        // Being on top of the stack is not the same as being reachable. Starting a campaign pops
        // the narrative screen and leaves the difficulty screen underneath inited, focused and
        // topmost for the whole twelve seconds the loading movie plays — so the layer happily
        // announced a screen that, to everyone else, had already gone. The stack's own gates say
        // otherwise, and they are the same ones the game consults before opening its pause menu.
        GameUI::StackState stack = GameUI::ReadStackState();
        bool movie = GameUI::MoviePlaying();
        bool gated = movie || (stack.valid && stack.Blocked());
        // ⛔ Cinematic mode is NOT one of those gates, and treating it as one cost a player three
        // minutes of silence on the Chosen reveal. HideUIForCinematics() hides only the screens
        // that do NOT declare bShowDuringCinematic; the ones that do stay inited, focused, on
        // top and taking input — which is how the pause menu opens during a cutscene at all. So
        // the refusal moves down to the SCREEN, one bit the game itself consults.
        bool cinematic = stack.valid && stack.cinematic;
        auto hiddenByCinematic = [&](void* screen) {
            return cinematic && !GameUI::ScreenShowsDuringCinematic(screen);
        };
        // Before the gates: the class-intro cinematic and the After Action walk-up are announced
        // while the game has the UI gated, which is when a sighted player sees them arrive. A
        // full-screen movie has its own announcement.
        if (!movie) {
            WatchArrivals();
            Recipes::WatchPendingResearch();
            Recipes::WatchPendingCovertLaunch();
        }
        if (gated != gGated) {
            gGated = gated;
            LOG_INFO("MenuNavigator: UI %s (movie %d, input blocked %d, screens hidden %d, "
                     "cinematic %d)",
                gated ? "gated — nothing is navigable" : "ungated", movie, stack.inputBlocked,
                stack.screensHidden, stack.cinematic);
        }
        if (cinematic != gCinematic) {
            gCinematic = cinematic;
            LOG_INFO("MenuNavigator: cinematic mode %s — screens declaring bShowDuringCinematic "
                     "stay attachable",
                cinematic ? "on" : "off");
        }
        if (gated) {
            // A world change (a quickload, a load from anywhere, a mission travel): the remembered
            // Geoscape entity belongs to the world being left.
            if ((!gGeoFocusKey.empty() || gGeoAvengerSite) && GameUI::LoadScreenShowing()) {
                LOG_INFO("MenuNavigator: world change - geoscape focus memory dropped");
                ForgetGeoFocus();
            }
            if (gAttached) {
                // Only the main menu and the new-game difficulty page, and only while a load is
                // under way: every other gate (a cinematic, a flight) re-attaches aloud.
                if ((gActive == &kMainMenuRecipe || gActive == &kDifficultyRecipe)
                    && GameUI::LoadScreenShowing()) {
                    gGateDetachRecipe = gActive;
                    gGateDetachScreen = gScreen;
                    gGateDetachMs = now;
                }
                Detach();
            }
            return;
        }
        // A cutscene that started UNDER an attached recipe takes its screen away exactly as a
        // hard gate would.
        if (gAttached && hiddenByCinematic(gScreen)) {
            Detach();
            return;
        }

        if (!gAttached) {
            // A held Geoscape title (WatchArrivals, earlier this tick, has already dropped it if
            // the map is gone or covered): attach nothing until it is spoken or dropped, so the
            // title cannot land after the tray's landing line. Bounded by kFlightGraceMs.
            if (gDeferredGeoTitle) {
                gPending = nullptr;
                gSettle = 0;
                return;
            }
            const Recipe* found = nullptr;
            void* screen = nullptr;
            for (const Recipe* recipe : kRecipes) {
                screen = recipe->Probe();
                // A screen a cutscene has hidden still reads inited and focused (cinematic mode
                // clears bIsVisible and nothing else), so every probe would happily find its
                // corpse. Keep looking: the screen the cutscene LEFT up may be further down the
                // roster than the one it took away.
                if (screen && hiddenByCinematic(screen))
                    screen = nullptr;
                if (screen) {
                    found = recipe;
                    break;
                }
            }
            if (!found) {
                gPending = nullptr;
                gSettle = 0;
                // Only interesting while a gap is open (the player just left a screen and is
                // waiting). Twice a second is enough to see how the state bits move, and the
                // 15 s cutoff keeps an idle loading screen from writing forever.
                // Every half second at first, then every five — a long gap is the interesting
                // one, so it must not be the one that goes unlogged.
                uint64_t idle = gDetachMs ? now - gDetachMs : 0;
                uint64_t every = idle < 15000 ? 500 : 5000;
                if (gDetachMs && idle < 180000 && now - gGapLogMs >= every) {
                    gGapLogMs = now;
                    void* shell = GameUI::FindMainMenuShell();
                    LOG_DEBUG("MenuNavigator: %llu ms with nothing to attach — stack valid %d "
                              "gated %d, UIFinalShell %p/0x%X, %s",
                        static_cast<unsigned long long>(idle), stack.valid, gated, shell,
                        GameUI::ScreenStateBits(shell),
                        GameUI::DescribeTrackedScreens().c_str());
                }
                // A world change leaves nothing to read for ten seconds or more, and to a player
                // who cannot see the loading art that silence is indistinguishable from a crash
                // — it is what the "it hangs on the menu" reports were really about. Keyed off
                // the game's own overlay so it can never fire during ordinary play, where having
                // no screen attached is simply normal.
                if (idle >= 1500 && (!gLoadSaidMs || now - gLoadSaidMs >= 10000)
                    && GameUI::LoadScreenShowing()) {
                    gLoadSaidMs = now;
                    Narrator::Say(Narrator::Channel::Focus, Vocab::Loading);
                }
                return;
            }
            if (found != gPending || screen != gScreen) {
                gPending = found;
                gScreen = screen;
                gSettle = 1; // §9 native settle: don't build against a half-constructed screen
                return;
            }
            if (++gSettle < kSettlePolls)
                return;
            gActive = found;
            Attach();
            return;
        }

        if (gActive->Probe() != gScreen) {
            Detach(/*covered*/ true);
            return;
        }

        // The ambient recipe's two extra states. Focused: the yield test hands input back the
        // moment the game raises its own UI over the keys (targeting). Unfocused: the layer is
        // DORMANT — no rebuilds, no differ, no live watch — because ten widget-tree reads a
        // second for a graph nobody is in would be pure cost, and every pointer in the stale
        // render is refreshed by the Rerender() that focus entry starts with.
        if (gActive->ambient) {
            if (gFocused && gActive->YieldFocus && gActive->YieldFocus())
                ExitAmbientFocus(/*silent*/ true);
            if (!gFocused)
                return;
        }

        // The frame differ (spec §7.3): rebuild, reconcile, and speak only if the focused
        // identity differs from the identity last spoken (game-driven changes, content shifts).
        // On a held identity, the live-part watch reports value changes instead.
        if (!gGraph->Rerender()) {
            Detach(); // screen emptied under us
            return;
        }
        if (HoldActivationQuiet())
            return;
        GraphNode* node = gGraph->CurrentNode();
        if (node && !(node->Id == gLastSpoken)) {
            GraphNode* from = gGraph->Current()->NodeAt(gLastSpoken);
            SpeakMove(from, node, ""); // differ landings (spec A7)
            WriteBackFocus(node);
        } else {
            WatchLiveParts(node);
        }
    } catch (const std::exception& e) {
        // Fault isolation (spec §7.9): a throw must not mute the layer or repeat every frame.
        LOG_ERROR("MenuNavigator: tick exception: %s", e.what());
        Detach();
    } catch (...) {
        LOG_ERROR("MenuNavigator: tick exception (unknown)");
        Detach();
    }
}

bool IsAttached()
{
    return gAttached;
}

bool OwnsInput()
{
    return gAttached && gFocused;
}

void NoteLoadCompleting()
{
    Recipes::NoteLoadStarted();
}

bool MenuAttached()
{
    return gAttached && !gActive->ambient;
}

bool ResearchPadDetailsActive()
{
    return gAttached && gActive == &kCommodityRecipe && Recipes::CommodityResearchPadActive();
}

bool BuildItemsPadActive()
{
    return gAttached && gActive == &kCommodityRecipe && Recipes::CommodityBuildItemsPadActive();
}

uint64_t PauseDetachedMs()
{
    return gPauseDetachMs;
}

const char* AttachedRecipeName()
{
    return (gAttached && gActive) ? gActive->logName : nullptr;
}

} // namespace MenuNavigator
