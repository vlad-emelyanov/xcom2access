#include "help_pages.h"
#include "avenger.h"
#include "free_aim.h"
#include "geo_scanner.h"
#include "hacking_screen.h"
#include "keyboard_gate.h"
#include "log.h"
#include "menu_navigator.h"
#include "narrator.h"
#include "tactical_hud.h"
#include "text_input.h"
#include "tile_reader.h"
#include "tutorial_reader.h"
#include "vocab.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstddef>
#include <cstdint>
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
const Vocab::Word kTacticalHud[] = {Vocab::HelpHud1, Vocab::HelpHud2};
const Vocab::Word kTacticalWorld[] = {Vocab::HelpWorld1, Vocab::HelpWorld2, Vocab::HelpWorld3,
    Vocab::HelpWorld4, Vocab::HelpWorld5, Vocab::HelpWorld6};
// The tutorial differs in one page only: I re-reads the tutorial message there, and the squad
// brief and the soldier switch are not live.
const Vocab::Word kTutorialWorld[] = {Vocab::HelpWorld1, Vocab::HelpWorld2, Vocab::HelpWorld3,
    Vocab::HelpTutorial4, Vocab::HelpWorld5, Vocab::HelpWorld6};
const Vocab::Word kGeoscape[] = {Vocab::HelpGeo1, Vocab::HelpGeo2};
const Vocab::Word kAvengerGrid[] = {Vocab::HelpAvenger1};
const Vocab::Word kMenu[] = {Vocab::HelpMenu1, Vocab::HelpMenu2};
// Unread has no page of its own: it speaks Vocab::NavHelpUnavailable directly.

// Controller mode: the same pages, worded in pad inputs (docs/input-map.md, the controller table).
const Vocab::Word kPadMultilineText[] = {Vocab::HelpPadText1};
const Vocab::Word kPadHacking[] = {Vocab::HelpPadHack1};
const Vocab::Word kPadFreeAim[] = {Vocab::HelpPadFree1, Vocab::HelpPadFree2};
const Vocab::Word kPadTargeting[] = {Vocab::HelpPadTarget1};
const Vocab::Word kPadTacticalHud[] = {Vocab::HelpPadHud1, Vocab::HelpPadHud2};
const Vocab::Word kPadTacticalWorld[] = {Vocab::HelpPadWorld1, Vocab::HelpPadWorld2,
    Vocab::HelpPadWorld3, Vocab::HelpPadWorld4, Vocab::HelpPadWorld5, Vocab::HelpPadWorld6};
const Vocab::Word kPadTutorialWorld[] = {Vocab::HelpPadWorld1, Vocab::HelpPadWorld2,
    Vocab::HelpPadWorld3, Vocab::HelpPadTutorial4, Vocab::HelpPadWorld5,
    Vocab::HelpPadWorld6};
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

} // namespace

void Speak()
{
    static Context sContext = Context::Unread;
    static size_t sPage = 0;
    static uint64_t sLastMs = 0;
    static bool sHave = false;

    const Context context = ComputeContext();
    const uint64_t now = GetTickCount64();

    if (context == Context::Unread) {
        sHave = false;
        Narrator::Say(Narrator::Channel::Aid, std::string(Vocab::NavHelpUnavailable));
        return;
    }

    const Pages& pages = kContexts[static_cast<size_t>(context)];
    if (sHave && context == sContext && now - sLastMs <= kRepeatWindowMs)
        sPage = (sPage + 1) % pages.count;
    else
        sPage = 0;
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
