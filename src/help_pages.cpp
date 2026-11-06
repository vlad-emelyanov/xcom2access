#include "help_pages.h"
#include "avenger.h"
#include "free_aim.h"
#include "geo_scanner.h"
#include "hacking_screen.h"
#include "input_arbiter.h"
#include "keyboard_gate.h"
#include "log.h"
#include "menu_navigator.h"
#include "narrator.h"
#include "script_call.h"
#include "tactical_hud.h"
#include "text_input.h"
#include "tile_reader.h"
#include "tutorial_reader.h"
#include "vocab.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace HelpPages {

namespace {

constexpr uint64_t kRepeatWindowMs = 8000;

// Most specific first; ComputeContext() walks the same order. A context's pages are its row in
// kContexts. ⛔ A word named here MUST exist in X2AccessVocab, both loc files and vocab.h:
// tools/check_localization.py reads this file for `Vocab::Help...` names and fails offline on
// one that is not declared, or declared and not listed here.
enum class Context : uint8_t {
    MultilineText,
    Hacking,
    FreeAim,
    Targeting,
    TacticalHud,
    TacticalWorld,
    TutorialWorld,
    Geoscape,
    AvengerGrid,
    Menu,
    Unread,
};

struct Pages {
    const Vocab::Word* words;    // keyboard-worded pages (mouse mode)
    const Vocab::Word* padWords; // the same pages worded for the pad (controller mode)
    size_t count;
};

// The pad pages mirror the keyboard pages one for one, so the page counter is shared.
template <size_t N, size_t M>
Pages MakePages(const Vocab::Word (&words)[N], const Vocab::Word (&padWords)[M])
{
    static_assert(N == M, "a pad page for every keyboard page");
    return Pages{words, padWords, N};
}

#define PAGES(arr, padArr) MakePages(arr, padArr)

const Vocab::Word kMultilineText[] = {Vocab::HelpText1};
const Vocab::Word kHacking[] = {Vocab::HelpHack1};
const Vocab::Word kFreeAim[] = {Vocab::HelpFree1, Vocab::HelpFree2};
const Vocab::Word kTargeting[] = {Vocab::HelpTarget1};
const Vocab::Word kTacticalHud[] = {Vocab::HelpHud1, Vocab::HelpHud2, Vocab::HelpSounds};
const Vocab::Word kTacticalWorld[] = {Vocab::HelpWorld1, Vocab::HelpWorld2, Vocab::HelpWorld3,
    Vocab::HelpWorld4, Vocab::HelpWorld5, Vocab::HelpWorld6, Vocab::HelpSounds};
// The tutorial differs in one page only: I re-reads the tutorial message there, and the squad
// brief and the soldier switch are not live.
const Vocab::Word kTutorialWorld[] = {Vocab::HelpWorld1, Vocab::HelpWorld2, Vocab::HelpWorld3,
    Vocab::HelpTutorial4, Vocab::HelpWorld5, Vocab::HelpWorld6, Vocab::HelpSounds};
const Vocab::Word kGeoscape[] = {Vocab::HelpGeo1, Vocab::HelpGeo2};
const Vocab::Word kAvengerGrid[] = {Vocab::HelpAvenger1};
const Vocab::Word kMenu[] = {Vocab::HelpMenu1, Vocab::HelpMenu2};
// Unread has no page of its own: it speaks Vocab::NavHelpUnavailable directly.

// Controller mode: the same pages, worded in pad inputs (docs/input-map.md, the controller table).
const Vocab::Word kPadMultilineText[] = {Vocab::HelpPadText1};
const Vocab::Word kPadHacking[] = {Vocab::HelpPadHack1};
const Vocab::Word kPadFreeAim[] = {Vocab::HelpPadFree1, Vocab::HelpPadFree2};
const Vocab::Word kPadTargeting[] = {Vocab::HelpPadTarget1};
const Vocab::Word kPadTacticalHud[] = {Vocab::HelpPadHud1, Vocab::HelpPadHud2,
    Vocab::HelpPadSounds};
const Vocab::Word kPadTacticalWorld[] = {Vocab::HelpPadWorld1, Vocab::HelpPadWorld2,
    Vocab::HelpPadWorld3, Vocab::HelpPadWorld4, Vocab::HelpPadWorld5, Vocab::HelpPadWorld6,
    Vocab::HelpPadSounds};
const Vocab::Word kPadTutorialWorld[] = {Vocab::HelpPadWorld1, Vocab::HelpPadWorld2,
    Vocab::HelpPadWorld3, Vocab::HelpPadTutorial4, Vocab::HelpPadWorld5,
    Vocab::HelpPadWorld6, Vocab::HelpPadSounds};
const Vocab::Word kPadGeoscape[] = {Vocab::HelpPadGeo1, Vocab::HelpPadGeo2};
const Vocab::Word kPadAvengerGrid[] = {Vocab::HelpPadAvenger1};
const Vocab::Word kPadMenu[] = {Vocab::HelpPadMenu1, Vocab::HelpPadMenu2};

const Pages kContexts[] = {
    PAGES(kMultilineText, kPadMultilineText), PAGES(kHacking, kPadHacking),
    PAGES(kFreeAim, kPadFreeAim), PAGES(kTargeting, kPadTargeting),
    PAGES(kTacticalHud, kPadTacticalHud), PAGES(kTacticalWorld, kPadTacticalWorld),
    PAGES(kTutorialWorld, kPadTutorialWorld), PAGES(kGeoscape, kPadGeoscape),
    PAGES(kAvengerGrid, kPadAvengerGrid), PAGES(kMenu, kPadMenu),
};
constexpr size_t kPagedContextCount = sizeof(kContexts) / sizeof(kContexts[0]);
static_assert(kPagedContextCount == static_cast<size_t>(Context::Unread),
    "every context before Unread needs a page row, in enum order");

// The same gates the claims use, flags only. Order is the answer to "which surface owns the
// keys right now": a modal text field and the hacking overlay are screens of their own; a
// non-ambient recipe (menu, Geoscape tray) took the surface outright; below that the tactical
// layer's three input modes, then the ant farm.
Context ComputeContext()
{
    if (TextInput::IsMultiLineActive())
        return Context::MultilineText;
    if (HackingScreen::IsActive())
        return Context::Hacking;
    if (MenuNavigator::MenuAttached())
        return GeoScanner::IsActive() ? Context::Geoscape : Context::Menu;
    if (FreeAim::IsActive())
        return Context::FreeAim;
    if (TacticalHUD::IsTargeting())
        return Context::Targeting;
    if (MenuNavigator::OwnsInput()) // the ambient recipe holds input: a HUD layer is focused
        return TacticalHUD::IsMissionActive() ? Context::TacticalHud : Context::Menu;
    if (TileReader::IsActive())
        return TutorialReader::InTutorialMission() ? Context::TutorialWorld
                                                   : Context::TacticalWorld;
    if (GeoScanner::IsActive())
        return Context::Geoscape;
    if (Avenger::IsGridActive())
        return Context::AvengerGrid;
    return Context::Unread;
}

// ---- the sound glossary (NS-094) ----
//
// The last page of the contexts that offer it is the "Sounds" page. Pressing the help key again
// ON that page opens the glossary: each further press steps one entry (name and meaning), A / Enter
// plays the entry just named, and after the last entry the help starts again at page one. The
// glossary lives as long as the repeat window and ends with a context change.
//
// The order MUST match the ENTRY_* constants of X2AccessSoundGlossary.uc.
const Vocab::Word kSoundEntries[] = {Vocab::HelpSndSightGained, Vocab::HelpSndSightLost,
    Vocab::HelpSndHighWest, Vocab::HelpSndHighMid, Vocab::HelpSndHighEast, Vocab::HelpSndLowWest,
    Vocab::HelpSndLowMid, Vocab::HelpSndLowEast, Vocab::HelpSndWallNorth, Vocab::HelpSndWallSouth,
    Vocab::HelpSndWallEast, Vocab::HelpSndWallWest, Vocab::HelpSndFlanked};
constexpr size_t kSoundEntryCount = sizeof(kSoundEntries) / sizeof(kSoundEntries[0]);

constexpr const char* kGlossaryClass = "X2AccessSoundGlossary";

// Game-thread state; the claims below only READ it from the window procedure.
Context sContext = Context::Unread;
size_t sPage = 0;
uint64_t sLastMs = 0;
bool sHave = false;
bool sGlossary = false;
size_t sEntry = 0;

// The contexts whose last page is the Sounds page: only where the tones can PLAY, which is the
// tactical layer (the cues are registered under the tactical sound manager alone). Everywhere else
// the glossary would steal Enter for nothing.
bool OffersGlossary(Context context)
{
    switch (context) {
    case Context::TacticalHud:
    case Context::TacticalWorld:
    case Context::TutorialWorld:
        return true;
    default:
        return false;
    }
}

// The claims' gate: a pure read of the state above and the same flags the context is built from.
// Evaluated in the window procedure, so it records nothing and calls nothing.
bool GlossaryOpen()
{
    return sGlossary && sHave && GetTickCount64() - sLastMs <= kRepeatWindowMs &&
           ComputeContext() == sContext;
}

// The pad's A is Backspace in the tactical world layer (docs/input-map.md); everywhere else a
// glossary context has it as Enter.
bool GlossaryOpenInWorld()
{
    return KeyboardGate::ControllerMode() && GlossaryOpen() &&
           (sContext == Context::TacticalWorld || sContext == Context::TutorialWorld);
}

// Play the entry just named, from the game tick. A tone that cannot be played here (no tactical
// sound manager, cue not registered, companion missing) is said as the vocabulary word, never
// silence. The sound itself is the feedback on success.
void PlayEntry()
{
    sLastMs = GetTickCount64(); // playing keeps the glossary open

    struct {
        int32_t entry;
    } params{static_cast<int32_t>(sEntry)};
    std::string result;
    if (GameUI::FindCompanionCDO(kGlossaryClass) &&
        GameUI::CallCompanion(kGlossaryClass, "PlayEntry", &params, &result) && result == "1")
        return;
    const std::string word(Vocab::Unavailable);
    if (!word.empty())
        Narrator::Say(Narrator::Channel::Aid, word);
}

std::function<void(const InputArbiter::KeyEvent&)> OnPlayPress()
{
    return [](const InputArbiter::KeyEvent& e) {
        if (e.down && !e.repeat && GlossaryOpen())
            PlayEntry();
    };
}

} // namespace

void Init()
{
    // First in the registry (Input::Init runs before every surface), so while the glossary is open
    // these win over the menu's and the HUD's Enter and the tile cursor's Backspace.
    InputArbiter::RegisterClaim({VK_RETURN, InputArbiter::ModNone, [] { return GlossaryOpen(); },
        OnPlayPress(), "sound glossary: play the entry (Enter, pad A)"});
    // Any other key closes the glossary at once, so the claims release the instant the player does
    // something else. An observer only RECORDS (it runs in the window procedure): one bool write.
    // The pad's own non-Enter inputs are the game's and never reach an observer; for those the
    // 8 s window still applies.
    InputArbiter::Observer closer;
    closer.onKey = [](const InputArbiter::KeyEvent& e) {
        const bool help = e.vk == VK_OEM_2 && (e.mods & InputArbiter::ModShift) != 0;
        if (e.vk == VK_RETURN || help || (e.vk == VK_BACK && GlossaryOpenInWorld()))
            return;
        sGlossary = false;
    };
    closer.description = "sound glossary: any other key closes it";
    InputArbiter::RegisterObserver(closer);
    InputArbiter::RegisterClaim({VK_BACK, InputArbiter::ModNone,
        [] { return GlossaryOpenInWorld(); }, OnPlayPress(),
        "sound glossary: play the entry (pad A in the tactical world)"});
}

void Speak()
{
    const Context context = ComputeContext();
    const uint64_t now = GetTickCount64();

    if (context == Context::Unread) {
        sHave = false;
        sGlossary = false;
        Narrator::Say(Narrator::Channel::Aid, std::string(Vocab::NavHelpUnavailable));
        return;
    }

    const Pages& pages = kContexts[static_cast<size_t>(context)];
    const bool repeat = sHave && context == sContext && now - sLastMs <= kRepeatWindowMs;
    if (!repeat)
        sGlossary = false;
    if (repeat && sGlossary) {
        // Stepping the glossary: the next entry, or past the last one back to page one.
        if (++sEntry < kSoundEntryCount) {
            sLastMs = now;
            const std::string entry = kSoundEntries[sEntry];
            if (entry.empty())
                LOG_WARN("HelpPages: sound entry %zu has no text", sEntry);
            else
                Narrator::Say(Narrator::Channel::Aid, entry);
            return;
        }
        sGlossary = false;
        sPage = 0;
    } else if (repeat && OffersGlossary(context) && sPage + 1 == pages.count) {
        // The Sounds page was just spoken: this press opens the glossary at its first entry.
        sGlossary = true;
        sEntry = 0;
        sLastMs = now;
        const std::string entry = kSoundEntries[0];
        if (entry.empty())
            LOG_WARN("HelpPages: sound entry 0 has no text");
        else
            Narrator::Say(Narrator::Channel::Aid, entry);
        return;
    } else if (repeat) {
        sPage = (sPage + 1) % pages.count;
    } else {
        sPage = 0;
    }
    sContext = context;
    sLastMs = now;
    sHave = true;

    // The saved input mode picks the wording: KeyboardGate's published flag, never an engine read.
    const bool pad = KeyboardGate::ControllerMode();
    std::string text = (pad ? pages.padWords : pages.words)[sPage];
    if (text.empty()) {
        // Vocab::Lookup already logged the missing key; nothing compiled in to fall back on.
        LOG_WARN("HelpPages: context %d page %zu has no text", static_cast<int>(context), sPage);
        return;
    }
    // NS-121: on the Labs research list the pad's right stick reads the project's details. A full
    // stop ends both parts, so a plain space joins them; it rides the first page, where the menu's
    // own movement keys are, so it is heard without asking for more.
    if (pad && context == Context::Menu && sPage == 0 && MenuNavigator::ResearchPadDetailsActive()) {
        const std::string research = Vocab::HelpPadResearch;
        if (!research.empty())
            text += " " + research;
    }
    // NS-125: the same on Engineering's Build Items, where the bumpers also change the category.
    if (pad && context == Context::Menu && sPage == 0 && MenuNavigator::BuildItemsPadActive()) {
        const std::string buildItems = Vocab::HelpPadBuildItems;
        if (!buildItems.empty())
            text += " " + buildItems;
    }
    // The first page of a multi-page context says there is more. Both parts end in a full stop,
    // so a plain space joins them.
    if (sPage == 0 && pages.count > 1) {
        const std::string more = pad ? std::string(Vocab::HelpPadMore) : std::string(Vocab::HelpMore);
        if (!more.empty())
            text += " " + more;
    }
    Narrator::Say(Narrator::Channel::Aid, text);
}

} // namespace HelpPages
