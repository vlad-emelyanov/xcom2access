#pragma once

// What a screen recipe is, and everything it is allowed to reach back into the navigator for.
//
// The recipes live in src/recipes/recipe_{shell,strategy,avenger,tactical}.cpp — one TU per
// surface family, the same axis docs/surfaces/*.md uses. They shared one 4168-line file with
// the attach state machine, and the coupling was invisible because everything was in one
// anonymous namespace: a recipe could reach any global in the file and nothing said which of
// them were contract and which were the state machine's private business. This header is that
// statement. It declares the contract — the Recipe struct, the three pieces of attach state a
// builder reads, the control-type registry, the two navigator entry points a node's action
// needs, and the companion-wire cache — and nothing else. Everything it declares is defined
// either in menu_navigator.cpp (the attach state and the registry) or in recipe_context.cpp
// (the wire cache); a recipe TU defines only its own recipes.
//
// ⛔ PROBE ORDER IS NOT DECLARED HERE. It is the kRecipes array literal in menu_navigator.cpp.
// See the comment there before adding a recipe.

#include "game_ui.h"
#include "vocab.h"
#include "wire_record.hpp"

#include "Graph/GraphAnnouncer.hpp"
#include "Graph/GraphBuilder.hpp"
#include "Graph/GraphSheet.hpp"
#include "Graph/KeyGraph.hpp"

#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace MenuNavigator {
namespace Recipes {

// The two directives the recipe bodies were written under, kept so the move could copy them
// unchanged. They are scoped to this namespace rather than dropped into a TU at large, and the
// only files that include this header are the navigator and its recipe TUs.
using namespace X2Access::Graph;
using namespace X2Access::Wire;

// Host-local announcement kind for the game's "!" badge (custom kinds are part of the kernel
// contract: they order wherever the type's Order places them and key user settings like the
// well-known ones).
constexpr const char* kKindAttention = "attention";

// ---- the recipe contract ----

// A screen recipe: how to find the screen, build its GraphRender, and name it on attach. The
// navigator hosts exactly one attached recipe at a time; probes run in kRecipes order.
struct Recipe {
    const char* logName;
    void* (*Probe)();                             // ready (focused) instance, or null
    std::unique_ptr<GraphRender> (*Build)();      // reads gScreen
    std::string (*ScreenName)();                  // spoken first on attach
    // The screen's UIList row selector, for FocusTarget::listIndex write-back; null on screens
    // whose controls all hang off plain panels (the shell, the Ironman choice, dialogs).
    bool (*SetListIndex)(void* screen, int index) = nullptr;

    // An AMBIENT recipe sits under a GAMEPLAY layer that keeps the keyboard: it attaches
    // SILENTLY and UNFOCUSED (no claims live, no differ running, no attach speech), and only
    // Tab focuses it. That is the tactical HUD's required state — attached-but-unfocused
    // while the tile cursor owns the arrows (CLAUDE.md, "The tactical layer: input ownership").
    // Every menu recipe leaves this false and behaves exactly as before.
    bool ambient = false;

    // Ambient recipes only, evaluated each tick WHILE FOCUSED: true means the game has taken
    // the input surface back (the shot HUD raised — targeting owns the arrows, Tab and F1-F8),
    // and the navigator unfocuses silently. The game's own UI change speaks next (the targeting
    // poll), so a spoken exit here would talk over it.
    bool (*YieldFocus)() = nullptr;

    // Ambient recipes only: the word spoken when Escape hands the keys BACK to the
    // gameplay layer underneath — what the arrows drive from then on ("Map" for the tile cursor,
    // "Rooms" for the ant farm). Named per recipe because two ambient layers now exist and the
    // player has to hear which one they fell back into. Null degrades to the tactical word.
    const Vocab::Word* ambientExitName = nullptr;

    // Structural-key prefix of the nodes whose activation REBUILDS the screen mid-transition
    // (the Avenger HUD's "ahud/sc/": A on a shortcut button hides the bar while the room it opens
    // comes up). When such a node is gone from the rebuilt render, the navigator does not speak
    // where the kernel's fallback parked focus (a stray dark event); it stays silent and puts
    // focus back on the node if it returns, until the next screen, a player action, or
    // kActivationQuietMs - and a window that closes with focus elsewhere speaks the landing then.
    // Null on every other recipe.
    const char* quietActivationPrefix = nullptr;

    // Run by the navigator's Detach while this recipe is still the active one: state the recipe
    // keeps between renders that belongs to ONE attach (the commodity list's right-stick cursor).
    void (*OnDetach)() = nullptr;
};

// Where the game's focus should follow ours (P11 write-back), per node.
struct FocusTarget {
    int listIndex = -1;      // >= 0: drive UIList.SetSelectedIndex to this row
    void* button = nullptr;  // drive UIPanel.SetSelectedNavigation onto this control
    bool clearList = false;  // deselect the row list first (leaving it for buttons/tabs)
    // Screens whose focus is more than "a row in a list": squad select has to place a CARD and
    // then a control within it, through the two calls the game's own controller path makes.
    // When set, it is the whole write-back and the fields above are ignored.
    std::function<void()> custom;
};

// ---- the attach state a builder reads (defined in menu_navigator.cpp) ----

// The screen the attached recipe was probed onto — what every Build() reads.
extern void* gScreen;

// Set by a secondary verb that spoke its own answer, so the navigator does not follow it with the
// focused node's state text (the covert launch refusal said "Confirm action, unavailable" and then
// the ops row's stray "selected"). The navigator clears it before every secondary press.
extern bool gSecondarySelfSpoke;

// The kernel's expanded-group set, for a builder that constructs its own GraphBuilder.
extern GraphState gState;

// Focus write-back targets (P11), filled in by the builder as it goes. ⛔ Reset by Attach(),
// never by a builder: these are raw widget pointers valid only for the render that produced
// them, and Build() is reached from a dozen places that would each have had to remember.
extern std::unordered_map<std::string, FocusTarget> gFocus;

// GetTickCount64 of the last CONTINUE pressed on the narrative screen (its button or X), 0 before
// any. The navigator stays quiet on the difficulty screen that CONTINUE leaves on top; a Back out
// of the narrative screen never sets it.
extern unsigned long long gCampaignStartMs;

// ---- the control-type registry (defined in menu_navigator.cpp) ----
//
// Spec §3.3: one registry, key collisions are an error. Declared here so a recipe TU can name
// a type without owning one; the definitions stay together in one file so the collision rule
// is checkable by reading a single block.
const ControlType& ButtonType();
const ControlType& TickerType();
const ControlType& TabType();
const ControlType& CheckboxType();
const ControlType& SliderType();
const ControlType& SpinnerType();
const ControlType& DropdownType();
const ControlType& TextType();
const ControlType& AbilityType();

// ---- what a node's action reaches back for (defined in menu_navigator.cpp) ----

// The activate handler every activatable node names as its action.
void OnActivate();

// Called from inside a node's OnActivate on an AMBIENT recipe (the tactical HUD layer): when the
// action returns, the layer is left for the gameplay layer underneath and its focus is forgotten,
// so the next entry starts at the first stop. For End Turn, which is the one action that
// is dangerous to stay standing on: a second press of the pad's accept button would end the next
// turn too. Deferred until the handler returns because the graph is mid-call while it runs.
void RequestAmbientExit();

// Called from the load list's activation on a save row: a load may now be in flight. UILoadGame
// pops itself the moment the save is read (ReadSaveGameComplete), before the map travel gates
// the UI, so the shell menu or pause menu underneath is focused for a few frames and its attach
// would read "Main menu, NEW GAME" as the game starts loading. The next attach of either menu
// inside the window is silent; any other recipe attaching (the failed-load dialog, the list
// itself again) ends the window.
void NoteLoadStarted();

// Called from a dialog's ACCEPT activation: the pause menu a dialog pop uncovers inside the next few
// seconds is the game leaving (Exit to Main Menu), so its resumed attach is silent.
void NoteDialogAccepted();

// The Space action for a control backed by a game panel: speak its hover tooltip.
std::function<void()> PanelTooltipAction(void* handle);
std::function<void()> ListItemTooltipAction(void* handle);

// ---- what the navigator calls back into a recipe TU for ----

// Defined with the geoscape recipe (recipe_strategy.cpp). Detaching has to hand the tray icon
// we hovered its matching MOUSE_OUT — the pair is symmetric (IN saves the camera location and
// sets bOverrideZoomHide, OUT restores and clears both), so leaving without it strands the pin
// in its hover state and leaves the camera parked on whatever site the player was last reading.
void ClearGeoscapeHover();

// ---- the companion wire cache (defined in recipe_context.cpp) ----

// The record grammar, the parse and the field readers live in src/wire_record.hpp — STL-only, so
// `tests/` can compile them without a game and pin the empty-value rule the format turns on.
// What follows is the engine-facing half: the call, the cache and the joins. It used to sit in
// the middle of the squad-select section, which is the only reason it ever looked squad-specific;
// every wire-backed recipe in all three families uses it.

// ONE outbound call per render, which is one per keypress — the same budget the tile cursor
// spends. Used wherever the widget tree cannot answer.
std::vector<WireRecord> FetchCompanionRecords(const char* className, const char* funcName);

// One recipe's companion words, held between renders and keyed on the widget pointers they
// describe. Five recipes need this and had five hand-written copies of it, which is how they came
// to disagree about the hazard below.
//
// Why cache at all: the navigator re-renders about ten times a second, so an uncached fetch is an
// outbound ProcessEvent per poll for words that usually cannot have changed. The game respawns a
// screen's rows whenever their content changes (ClearItems + a fresh panel per item), so a changed
// pointer set is an exact, self-invalidating key for almost everything.
//
// ⛔ Almost. The key is COMPARED and never dereferenced, so the never-cache-a-UObject-pointer rule
// is satisfied by construction — but a key that MATCHES is not proof the screen is the same one.
// UE3 reuses freed addresses, so an in-place repopulation can land the new widgets on the old
// ones' addresses and produce a matching key over stale words. That is not hypothetical: it is
// what `InvalidatePersonnelWords` was written for, and the reasoning is a property of the engine
// rather than of the personnel screen. So the rule is now uniform — every verb this layer fires
// that repopulates a screen calls `Invalidate()`, and `Detach()` calls `InvalidateWireCaches()`.
//
// `extra` is a second discriminator for a payload that also depends on something that is not a
// pointer (the commodity list's selected row — the card is the selection's shadow); `alwaysStale`
// is the debris room's deliberate unconditional re-ask while its picker is open.
class WireCache {
public:
    WireCache(const char* className, const char* funcName) : mClass(className), mFunc(funcName)
    {
        All().push_back(this);
    }

    const std::vector<WireRecord>& Get(std::vector<void*> key, long long extra = 0,
        bool alwaysStale = false)
    {
        if (!mWarm || alwaysStale || extra != mExtra || key != mKey) {
            mRecords = FetchCompanionRecords(mClass, mFunc);
            mKey = std::move(key);
            mExtra = extra;
            mWarm = true;
            mGeneration++;
        }
        return mRecords;
    }

    /// Bumped on every actual re-ask, so a caller that DERIVES something from the records (the
    /// save screen indexes them) can tell "the cache answered" from "the cache refetched"
    /// without keeping a second copy of the key.
    unsigned Generation() const { return mGeneration; }

    /// Drop the cache so the next Get re-asks, whatever the key says.
    void Invalidate() { mWarm = false; }

    /// Bumped by every InvalidateAll (Detach calls it), so a holder of words kept OUTSIDE the
    /// cache can tell "a screen went away since I last looked" without a pointer compare.
    static unsigned& Epoch()
    {
        static unsigned epoch = 0;
        return epoch;
    }

    static void InvalidateAll()
    {
        Epoch()++;
        for (WireCache* cache : All())
            cache->Invalidate();
    }

private:
    // Function-local so the registry is alive before the first cache's constructor runs, whatever
    // order the file-scope caches are built in. That mattered when they all sat in one file; it
    // matters more now that they are spread over three recipe TUs, because cross-TU static
    // initialization order is unspecified and a namespace-scope registry could be constructed
    // after the caches that register into it. `All` is inline, so there is exactly one `caches`
    // across the whole binary and InvalidateAll really does reach every cache.
    static std::vector<WireCache*>& All()
    {
        static std::vector<WireCache*> caches;
        return caches;
    }

    const char* mClass;
    const char* mFunc;
    std::vector<WireRecord> mRecords;
    std::vector<void*> mKey;
    long long mExtra = 0;
    unsigned mGeneration = 0;
    bool mWarm = false;
};

// Drops every recipe's cached companion words. Called by Detach(); see the WireCache comment
// above for why a pointer key alone cannot be trusted across a screen change.
void InvalidateWireCaches();

// ---- the recipe boilerplate every family repeated ----

// The probe almost every menu recipe shares: the screen's own finder, and only while the screen
// is the FOCUSED one. A template over the finder so each instantiation is still a distinct,
// capture-free function the Recipe struct can hold as its Probe pointer — seventeen recipes had
// grown seventeen identical bodies of this.
template <void* (*FindScreen)()>
void* ProbeFocused()
{
    void* screen = FindScreen();
    return (screen && GameUI::IsScreenFocused(screen)) ? screen : nullptr;
}

// The screen-name shape the wire-backed recipes share: the header record's title, its subtitle
// joined on by the kernel's phrase rule, and the recipe's own fallback when the companion had
// nothing (not loaded, or the screen mid-build).
std::string NameFromHeader(const std::vector<WireRecord>& records, const std::string& fallback);

// One companion verb carrying a single int, then the cache dropped — the pair every
// companion-owned verb needs together: the verbs repopulate the screen's rows, and a fresh
// widget landing on a freed address would otherwise serve the OLD words through a matching
// pointer key (the WireCache hazard note above). False when the call could not be made; the
// bridge logs why.
bool CallCompanionVerb(WireCache& cache, const char* className, const char* funcName, int value);

// The wire-cache key almost every wire-backed recipe builds: the row handles in order, then the
// screen. The game respawns rows whenever their content changes, so this is the
// self-invalidating key the WireCache comment describes; `extra` and `alwaysStale` pass through
// for the recipes whose payload depends on more than the pointers.
template <typename Row>
const std::vector<WireRecord>& FetchWordsKeyedOnRows(WireCache& cache, void* screen,
    const std::vector<Row>& rows, long long extra = 0, bool alwaysStale = false)
{
    std::vector<void*> key;
    key.reserve(rows.size() + 1);
    for (const Row& row : rows)
        key.push_back(row.handle);
    key.push_back(screen);
    return cache.Get(std::move(key), extra, alwaysStale);
}

// Join the parts a card names, dropping the ones the game is not showing — through
// AppendPhrase, never a bare ", ". See the definitions for what each one is for.
std::string JoinParts(const WireRecord& rec, std::initializer_list<const char*> keys);
std::string JoinPhrases(const std::string& first, const std::string& second);

// The "how to go back" hints, worded for the input the player is using: Escape on the keyboard,
// B in controller mode (KeyboardGate::ControllerMode, the published flag). Read at the moment the
// hint is composed. Mouse mode is the keyboard wording, unchanged.
std::string CommodityLeaveHintText();
std::string GeoscapeLeaveHintText();

// The first record of a given `kind` in a payload, or null.
const WireRecord* FindRecord(const std::vector<WireRecord>& records, const char* kind);

// ---- the resource strip, shared by every recipe whose screen shows one ----

// Append `UIAvengerHUD.ResourceContainer` as a TRAILING Tab stop, one node per resource, and
// answer whether anything was added. Six recipes call this and it must stay ONE implementation:
// the strip is one widget on one screen, so two readers of it would be exactly the duplication
// docs/surfaces/README.md exists to prevent.
//
// ⛔ TRAILING, and not by taste. Attach lands on stop 0, so a resources stop built FIRST would
// open every commodity list, every room and every geoscape on the supplies figure instead of on
// the screen's own content — the strip is context a player consults, never the thing they came
// for. Tab reaches it in one press from anywhere in the screen.
//
// ⛔ It adds NOTHING when the game is not drawing the strip. `ReadResourceStrip().showing` is the
// game's own answer, and it is false for the whole early tutorial and for the Avenger in flight;
// a stop that appeared there would hand a blind player figures no sighted player can see.
bool AddResourceStop(GraphBuilder& b);

// The tactical HUD graph's TRAILING `score` stop on a Legacy Pack ladder or challenge mission:
// the running score and, in a challenge, the countdown, read the way the score HUD draws them.
// Adds nothing outside those modes. Defined in recipe_tle_mission.cpp (the score HUDs are
// narrate-only: no widget a player acts on, so no recipe — docs/tle-mission-recon.md §1).
bool AddTLEHudStop(GraphBuilder& b);

// Speaks "Research started" for a choose-research press that raised the Switch Research dialog,
// once the dialog is answered and the research state shows the project running. Called from the
// navigator's tick; silent when nothing is pending. Defined in recipe_avenger.cpp.
void WatchPendingResearch();

// Speaks "Covert action started" for a CONFIRM ACTION press once its confirm alert is accepted
// and the action is running. Called from the navigator's tick beside WatchPendingResearch; silent
// when nothing is pending. Defined in recipe_strategy.cpp.
void WatchPendingCovertLaunch();

} // namespace Recipes
} // namespace MenuNavigator
