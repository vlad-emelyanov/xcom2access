// X2AccessVocab
// Every word of OURS that reaches a player, in one place, on the vanilla localization system.
//
// The game's words stay the game's: a cover type, a hit result, a unit's name, an ability's name,
// an objective sentence are all read off the template or the screen that owns them. This class
// holds ONLY what the game has nowhere — the tile cursor's compass, the scanner's category names,
// "Press again to move". Before adding a key here, look for the game's own word first.
//
// ONE class, deliberately. A localized var declared on two classes and populated on one fails
// silently (docs/engine-notes.md, the double-space tell), so every localized var the companion
// owns is declared here and nowhere else, and every reader reads it through default. Native reads
// the same values off this class's CDO by property name (docs/localization.md).
//
// The values live in Localization/X2AccessCompanion.<lang> under [X2AccessVocab]. The tracked
// files are UTF-8; X2ModBuildCommon rewrites them to UTF-16 in staging, which is what the engine
// reads. A key missing from a language file reads as "" — the readers treat "" as "say nothing",
// so a missing key is a silent gap, and the .int file is the reference every other language is
// checked against.
//
// WORD ORDER is the translator's. A template carries vanilla's own tags — <XGParam:IntValue0/>,
// <XGParam:IntValue1/>, <XGParam:StrValue0/> — and the Fill functions below expand them through the
// game's XGParamTag exactly as UIArmory or SeqAct_ExpandLocalizedString do. The translator moves
// a tag, never the code.
//
// PLURALS. Vanilla has no rule (393 Singular/Plural pairs picked by == 1), so this class has one:
// a counted noun is THREE keys, <Name>_One, <Name>_Few and <Name>_Many, each a template over
// IntValue0, and Count() picks by PluralRule. Under the default English rule One is for exactly 1
// and everything else is Many; under "slavic" the last two digits decide (1, 21, 31 One; 2-4,
// 22-24 Few; 5-20, 25-30 and every 11-14 Many). English fills One and Many and leaves Few empty;
// an empty form falls to Many, and an empty Many falls to One, so a half-filled file still speaks.
//
// GC rule: this object is a CDO — value-typed state only, never object references. It holds no
// state at all; everything is static.

class X2AccessVocab extends Object;

// "" or "english": One is exactly 1. "slavic": the last-two-digits rule. Set once per language
// file, not per word.
var localized string PluralRule;

// Speech normaliser (src/speech_normalise.cpp). Every all-caps word of two or more letters is spoken
// in sentence case; the words listed here stay in capitals because a reader should spell them.
// Separate words with spaces or commas, upper case. Add a word here when a reader says an
// acronym wrong in sentence case, never by editing native code.
var localized string SpeechAcronyms;
// The word spoken for XCOM in any case (the game writes it as a name, readers want a word).
var localized string SpeechXcomWord;
var localized string ScreenUnnamed;
var localized string SectionUnnamed;
var localized string CompanionNotLoaded;
var localized string KeyBindingsFallback;
var localized string KeyBindingPrompt;
var localized string KeyBound;
var localized string ItemFallback;
var localized string InvalidCategory;
var localized string InvalidDirection;
var localized string NarrationDropped_One;
var localized string NarrationDropped_Few;
var localized string NarrationDropped_Many;

// Native UI vocabulary, loaded from this class's CDO on the game tick.
var localized string StartupActive;
var localized string HackCancelled;
var localized string EngineVolume;
var localized string EngineRate;
var localized string EngineBraille;
var localized string EngineSpeech;
var localized string EngineFeatures;
var localized string EngineLabel;
var localized string EngineBackendUnavailable;
var localized string EngineTtsUnavailable;
var localized string EngineNone;
var localized string NavHelpUnavailable;
var localized string HelpMore;
var localized string HelpPadMore;
var localized string HelpWorld1;
var localized string HelpWorld2;
var localized string HelpWorld3;
var localized string HelpWorld4;
var localized string HelpTutorial4;
var localized string HelpWorld5;
var localized string HelpWorld6;
var localized string HelpHud1;
var localized string HelpHud2;
var localized string HelpTarget1;
var localized string HelpFree1;
var localized string HelpFree2;
var localized string HelpHack1;
var localized string HelpText1;
var localized string HelpAvenger1;
var localized string HelpGeo1;
var localized string HelpGeo2;
var localized string HelpMenu1;
var localized string HelpMenu2;
var localized string HelpPadWorld1;
var localized string HelpPadWorld2;
var localized string HelpPadWorld3;
var localized string HelpPadWorld4;
var localized string HelpPadTutorial4;
var localized string HelpPadWorld5;
var localized string HelpPadWorld6;
var localized string HelpPadHud1;
var localized string HelpPadHud2;
var localized string HelpPadTarget1;
var localized string HelpPadFree1;
var localized string HelpPadFree2;
var localized string HelpPadHack1;
var localized string HelpPadText1;
var localized string HelpPadAvenger1;
var localized string HelpPadGeo1;
var localized string HelpPadGeo2;
var localized string HelpPadMenu1;
var localized string HelpPadMenu2;
var localized string HelpPadResearch;
var localized string HelpPadBuildItems;
var localized string SurfaceReportReader;
var localized string SurfaceBondReader;
var localized string SurfaceChosenReader;
var localized string SurfaceSkyrangerReader;
var localized string SurfaceUnitReader;
var localized string SurfaceTileReader;
var localized string SurfaceShotReader;
var localized string SurfaceObjectScanner;
var localized string SurfaceHackingReader;
var localized string SurfaceGeoscapeScanner;
var localized string SurfaceAimReader;
var localized string SurfaceAvengerReader;
var localized string ObjectiveOfFormat;
var localized string ObjectiveTurnsMany;
var localized string ObjectiveTurnsFew;
var localized string ObjectiveTurnsOne;
var localized string SuppliesCountMany;
var localized string SuppliesCountFew;
var localized string SuppliesCountOne;
var localized string ObjectiveUnavailable;
var localized string ObjectiveLocked;
var localized string ObjectiveExpired;
var localized string ObjectiveUnlimited;
var localized string ObjectiveNoneListed;
var localized string ObjectiveFailed;
var localized string ObjectiveCompleted;
var localized string ObjectiveWarning;
var localized string ObjectivePickedUp;
var localized string ObjectiveRecovered;
var localized string ObjectiveDestroyed;
var localized string ObjectiveRescued;
var localized string ObjectiveDead;
var localized string ObjectiveAvailable;
var localized string ObjectiveCrates;
var localized string ObjectiveEvidence;
var localized string ObjectiveCivilian;
var localized string PercentManyFormat;
var localized string PercentFewFormat;
var localized string PunctTilde;
var localized string PunctRightBrace;
var localized string PunctBar;
var localized string PunctLeftBrace;
var localized string PunctBacktick;
var localized string PunctUnderscore;
var localized string PunctCaret;
var localized string PunctRightBracket;
var localized string PunctBackslash;
var localized string PunctLeftBracket;
var localized string PunctAt;
var localized string PunctQuestion;
var localized string PunctGreaterThan;
var localized string PunctEquals;
var localized string PunctLessThan;
var localized string PunctSemicolon;
var localized string PunctColon;
var localized string PunctSlash;
var localized string PunctDot;
var localized string PunctDash;
var localized string PunctComma;
var localized string PunctPlus;
var localized string PunctStar;
var localized string PunctRightParen;
var localized string PunctLeftParen;
var localized string PunctApostrophe;
var localized string PunctAmpersand;
var localized string PunctPercent;
var localized string PunctDollar;
var localized string PunctHash;
var localized string PunctQuote;
var localized string PunctExclamation;
var localized string PunctSpace;
var localized string ColourGreyishPrefix;
var localized string ColourLightPrefix;
var localized string ColourDarkPrefix;
var localized string ColourPink;
var localized string ColourPurple;
var localized string ColourBlue;
var localized string ColourTeal;
var localized string ColourGreen;
var localized string ColourYellow;
var localized string ColourOrange;
var localized string ColourRed;
var localized string ColourGreyishBrown;
var localized string ColourBrown;
var localized string ColourGrey;
var localized string ColourWhite;
var localized string ColourBlack;
var localized string TabFallbackFormat;
var localized string KnowledgeChangeFormat;
var localized string PercentFormat;
var localized string PositionFormat;
var localized string SurfaceUnavailableFormat;
var localized string CommandFallbackFormat;
var localized string AbilityHotkeyFormat;
var localized string AbilityFallbackFormat;
var localized string DoomDownFormat;
var localized string DoomUpFormat;
var localized string FractionFormat;
var localized string MeterLevelFormat;
var localized string BondLevelFormat;
var localized string LadderRowFormat;
var localized string ScreenMainMenu;
var localized string ScreenOptionsFallback;
var localized string ScreenModConfigFallback;
var localized string ModConfigNoPage;
var localized string RoleButton;
var localized string RoleTicker;
var localized string RoleTab;
var localized string RoleTable;
var localized string TableBlank;
var localized string RoleCheckbox;
var localized string RoleSlider;
var localized string RoleSpinner;
var localized string RoleDropdown;
var localized string Disabled;
var localized string Attention;
var localized string My2KAccount;
var localized string My2KLinked;
var localized string My2KNotLinked;
var localized string My2KOffline;
var localized string ScreenDifficultyFallback;
var localized string ScreenSoundtrackFallback;
var localized string ScreenDialog;
var localized string ScreenLadderDifficultyFallback;
var localized string MedalEarned;
var localized string EmptySlot;
var localized string PCSLabel;
var localized string ScreenScoringFallback;
var localized string ScreenLadderUpgradeFallback;
var localized string ScreenLadderSquadFallback;
var localized string ScreenLadderMedalFallback;
var localized string ScreenMedalProgressFallback;
var localized string ScreenLadderEndFallback;
var localized string ScreenChallengePostFallback;
var localized string ScreenChallengeEventFallback;
var localized string RewardAlreadyUnlocked;
var localized string ScreenPopup;
var localized string PopupNoText;
var localized string PopupDismiss;
var localized string ControllerReconnected;
var localized string CinematicStart;
var localized string CinematicStartPad;
var localized string ScreenMissionBlade;
var localized string MissionBladeNoText;
var localized string MissionBladePadA;
var localized string ReportNoText;
var localized string LegalDocumentNoText;
var localized string ScreenResearchUnlocked;
var localized string ScreenSquadSelectFallback;
var localized string SquadCardHint;
var localized string SquadCardHintPad;
var localized string SoldierFallback;
var localized string UtilitySlotFallback;
var localized string ScreenLoadoutFallback;
var localized string LoadoutEmptySlot;
var localized string ScreenAfterActionFallback;
var localized string ScreenMissionSummaryFallback;
var localized string SummaryNoText;
var localized string SaveLoadEmpty;
var localized string SaveLoadBusy;
var localized string KeyBackspace;
var localized string KeyBackspacePad;
var localized string ScreenRoomFallback;
var localized string RoomNoActions;
var localized string RoomFunctionFallback;
var localized string RoomUrgent;
var localized string RoomWarning;
var localized string RoomNoStaff;
var localized string RoomPickStaff;
var localized string RoomSlotLocked;
var localized string ScreenChooseUpgradeFallback;
var localized string ScreenCommodityFallback;
var localized string CommodityEmpty;
var localized string CommodityLeaveHint;
var localized string CommodityLeaveHintPad;
var localized string CommodityUnaffordable;
var localized string CommodityOwned;
var localized string CommodityShortfall;
var localized string CommodityBuilt;
var localized string CommodityQueued;
var localized string CommodityDone;
var localized string CommodityResearchStarted;
var localized string CommodityLeft;
var localized string CommodityPurchased;
var localized string ImplantCannotEquip;
var localized string ScreenBlackMarketSellFallback;
var localized string SellItemFallback;
var localized string ResourceLow;
var localized string ResourceCritical;
var localized string Resources;
var localized string UnstaffedEngineers;
var localized string ResourcesNotRead;
var localized string PolicyEmptySlot;
var localized string PolicyHeld;
var localized string PolicyReadOnly;
var localized string PolicyDropTarget;
var localized string PolicyCantPlace;
var localized string PolicyCantPick;
var localized string PolicyCantMove;
var localized string PolicyPutBack;
var localized string PolicyPickedUp;
var localized string PolicyPlaced;
var localized string PolicySlotNumber;
var localized string PolicyReturnedToHand;
var localized string PolicyRemoved;
var localized string ScreenPersonnelFallback;
var localized string PersonnelEmpty;
var localized string PersonnelPromote;
var localized string ScreenPromotion;
var localized string PromoRankFallback;
var localized string PromoOwned;
var localized string PromoAvailable;
var localized string PromoUnaffordable;
var localized string PromoPrereq;
var localized string PromoSpent;
var localized string PromoLater;
var localized string PersonnelSortBy;
var localized string SortAscending;
var localized string SortDescending;
var localized string ScreenChosenInfoFallback;
var localized string ScreenSkyrangerArrivesFallback;
var localized string BondsEmpty;
var localized string BondCreateFallback;
var localized string ScreenMonthlyReportFallback;
var localized string ScreenRecruitsFallback;
var localized string RecruitsEmpty;
var localized string RecruitHired;
var localized string ScreenCustomizeFallback;
var localized string ScreenCustomizeOptionsFallback;
var localized string CustomizeColours;
var localized string ColourUnknown;
var localized string ScreenCharacterPoolFallback;
var localized string ScreenPoolFilesFallback;
var localized string PoolEmptyFallback;
var localized string PoolEditFallback;
var localized string PoolFilesEmpty;
var localized string ScreenRewardsRecapFallback;
var localized string RecapNoText;
var localized string ScreenCovertReportFallback;
var localized string CovertReportNoText;
var localized string CovertReportCardFallback;
var localized string CovertActionStarted;
var localized string CovertSlotAssigned;
var localized string CovertSlotCleared;
var localized string CovertCostPaid;
var localized string CovertCostRefunded;
var localized string CovertStaffCleared;
var localized string ScreenArmoryFallback;
var localized string ArmoryRowFallback;
var localized string ScreenWeaponUpgradeFallback;
var localized string ScreenWeaponPatternFallback;
var localized string StopWeaponStats;
var localized string WeaponSlotsMirror;
var localized string ScreenLootFallback;
var localized string LootEmpty;
var localized string CharInfoNoValue;
var localized string GeoscapeLeaveHint;
var localized string GeoscapeLeaveHintPad;
var localized string GeoscapeResNetOn;
var localized string GeoscapeResNetOff;
var localized string DifficultyConfirmHintPad;
var localized string GeoscapeTrayEmpty;
var localized string GeoscapeUnmetFaction;
var localized string GeoscapeRegionActions;
var localized string GeoscapeCannotAfford;
var localized string GeoscapeNoComms;
var localized string AdventNoHidden;
var localized string AdventRevealRefused;
var localized string AdventNoActive;
var localized string TextInputRole;
var localized string TextInputEmpty;
var localized string TextInputStart;
var localized string TextInputEnd;
var localized string TextInputDeleted;
var localized string TextInputConfirmHint;
var localized string Loading;
var localized string GroupDifficulty;
var localized string GroupCampaignOptions;
var localized string ScreenTacticalHud;
var localized string TacticalWorldMode;
var localized string StopSoldier;
var localized string StopCommands;
var localized string StopTargets;
var localized string ScreenAvengerHud;
var localized string AvengerRoomsMode;
var localized string StopShortcuts;
var localized string StopToDo;
var localized string StopEvents;
var localized string EventNoEstimate;
var localized string IconLeftMouse;
var localized string IconRightMouse;
var localized string IconMouseWheelClick;
var localized string IconMouseWheelScroll;
var localized string IconMouseButton4;
var localized string IconMouseButton5;
var localized string IconArrowLeft;
var localized string IconArrowRight;
var localized string IconArrowUp;
var localized string IconArrowDown;
var localized string TutorialDismiss;
var localized string TutorialDismissPad;
var localized string PhotoboothLeave;
var localized string PhotoboothLeavePad;
var localized string PhotoReviewPosition;
var localized string TutorialRejected;
var localized string TutorialNoMessage;
var localized string TutorialReaderUnavailable;


// ---------------------------------------------------------------------------
// Shared by the tile cursor and the object scanner
// ---------------------------------------------------------------------------

var localized string NoUnitSelected;

// A count of tiles, the distance clause of both surfaces.
var localized string Tiles_One;
var localized string Tiles_Few;
var localized string Tiles_Many;

// The reachability words — the blue/yellow move highlight, spoken. Same three words on a tile and
// on a marker, so the two surfaces agree by construction.
var localized string ReachOneAction;
var localized string ReachDash;
var localized string ReachOutOfRange;
var localized string ReachYourTile;

var localized string ViaSquadsight;
// A source-displayed hold: the game's source word, then the unit it holds (Mind Controller: James Thompson).
var localized string SustainLink;
var localized string Flanked;

// A bearing from the soldier or the scan origin: ONE distance and ONE direction ("7 tiles west"),
// then the floors up or down when there are any. The distance phrase is Tiles_*, the direction one
// of the eight compass words, joined by the OffsetBearing template (StrValue0 distance, StrValue1
// direction) so a translator can move either.
var localized string OffsetBearing;
var localized string CompassNorth;
var localized string CompassNorthEast;
var localized string CompassEast;
var localized string CompassSouthEast;
var localized string CompassSouth;
var localized string CompassSouthWest;
var localized string CompassWest;
var localized string CompassNorthWest;
var localized string OffsetUpBare;
var localized string OffsetDownBare;
var localized string FloorsUp_One;
var localized string FloorsUp_Few;
var localized string FloorsUp_Many;
var localized string FloorsDown_One;
var localized string FloorsDown_Few;
var localized string FloorsDown_Many;

// Interactive objects the game left unnamed, and their state.
var localized string Door;
var localized string DoorOpen;
var localized string DoorClosed;
var localized string HackableObject;
var localized string InteractiveObject;
// A destructible prop that explodes when destroyed (XComDestructibleActor.HasRadialDamage), for the
// props the game names nowhere: a car, a fuel tank, a canister carry no localized words at all.
var localized string ExplosiveObject;
var localized string Passage;
var localized string LockedStrength;
var localized string Hacked;
var localized string HasLoot;

var localized string Loot;
var localized string LootAvailableExpires;
var localized string AutoLootNote;
var localized string LootFrom;
var localized string PsiLoot;
var localized string LootExpires;
var localized string InTurns_One;
var localized string InTurns_Few;
var localized string InTurns_Many;

// Hazards on a tile, by type. The scanner's per-type ring and the cursor's per-tile line share them.
var localized string Fire;
var localized string Smoke;
var localized string Poison;
var localized string Acid;
var localized string Hazard;

var localized string EvacZone;
var localized string EvacZoneNoClearance;
var localized string EvacSize;
var localized string EvacInside;
var localized string EvacNoFreeTile;
var localized string EvacSpotOf;
var localized string NoEvacSpot;
var localized string NoSpotsForAbility;
var localized string NoThrowSpot;
var localized string ThrowSpotsCapped;
var localized string ThrowSpotOf;
var localized string ThrowSpotHits_One;
var localized string ThrowSpotHits_Few;
var localized string ThrowSpotHits_Many;
var localized string AvengerRamp;
var localized string RampOnCount;
var localized string RampNoFreeTile;
var localized string RampNotOn;
var localized string AscensionPlatform;
var localized string PlatformOnCount;
var localized string PlatformNoFreeTile;
var localized string PlatformNotOn;

var localized string DetectionZone;
var localized string TowerDetection;

var localized string Ally;
var localized string Enemy;
var localized string Civilian;
var localized string RescueCivilian;
var localized string AttackArea;

var localized string Ramp;
var localized string Ladder;
var localized string Water;

// ---------------------------------------------------------------------------
// The tile cursor
// ---------------------------------------------------------------------------

var localized string MapEdge;
var localized string TopFloor;
var localized string BottomFloor;
var localized string CursorOn;
var localized string CursorJumped;
var localized string NoMarkerSelected;

var localized string NoMoveAvailable;
var localized string AlreadyHere;
var localized string CannotStandThere;
var localized string CannotStopThere;
var localized string Nearest;
var localized string PressAgainToMove;
var localized string Moving;
var localized string CannotMoveThere;

var localized string Unexplored;
var localized string Impassable;
var localized string CannotStandHere;
var localized string Clear;
var localized string TileCoords;
var localized string SeenBy;

var localized string NotTargetable;
var localized string NoTargets;
var localized string TargetsHeading;

// Cover on a tile's edge, one key per edge and height so a translator declines the direction
// freely. Russian follows the game's TargetHighCover/TargetLowCover vocabulary.
var localized string NoCover;
var localized string FullCoverNorth;
var localized string FullCoverSouth;
var localized string FullCoverEast;
var localized string FullCoverWest;
var localized string HalfCoverNorth;
var localized string HalfCoverSouth;
var localized string HalfCoverEast;
var localized string HalfCoverWest;
// The side of a covered edge, spoken after the knock in cover mode 1 (X2AccessCoverCues).
var localized string CoverSideNorth;
var localized string CoverSideSouth;
var localized string CoverSideEast;
var localized string CoverSideWest;

// Shared tactical target readouts and the blocked landing warning.
var localized string TargetHealth;
var localized string TargetShield;
var localized string TargetArmor;
var localized string BlockedLands;
var localized string BlockedLandsOwnTile;
var localized string BlockedHits;
var localized string BlockedHitsOwnTile;
var localized string VictimAtCentre;
var localized string VictimAtEdge;
var localized string ExplosiveFalloffNote;
var localized string AbilityAtTarget;
var localized string DamageDealt;
var localized string ShieldAbsorbs;
var localized string ArmorBlocks;
var localized string NoShieldLeft;
var localized string SquadConcealmentBroken;
var localized string UnitRevealed;
var localized string UnitEvacuated;
var localized string EnemySighted;
var localized string NewEnemyType;
var localized string SightedInView;
var localized string SightedMoved;
var localized string SightedLeft;
var localized string EnemiesMoved_One;
var localized string EnemiesMoved_Few;
var localized string EnemiesMoved_Many;
var localized string ReinforcementsTransport;
var localized string ReinforcementsPsiGate;
var localized string ReinforcementsDrop;
var localized string ChosenArrives;
var localized string ReinforcementFlare;

// Tactical HUD, target strip, shot breakdown and free aim.
var localized string NotTargeting;
var localized string NoAbilitySelected;
var localized string NoFreeAimBreakdown;
var localized string NoShotBreakdown;
// LT+Y on a target the shot HUD shows no hit chance for (every non-unit target: StandardAim sets
// HideShotBreakdown for them). Joined after the target name with a comma, never a colon: the name
// can already be "Objective: <name>".
var localized string NoHitChanceShown;
var localized string PercentValue;
var localized string PercentWord;
var localized string FreeAimLabel;
var localized string Cooldown_One;
var localized string Cooldown_Few;
var localized string Cooldown_Many;
var localized string Charges_One;
var localized string Charges_Few;
var localized string Charges_Many;
var localized string AbilityObjective;
var localized string FreeAimNoTarget;
var localized string NoTarget;
var localized string NumberRange;
var localized string BlastEmpty;
var localized string BlastLabel;
var localized string BlastArea;
var localized string BlastSize;
var localized string EnemiesVisible_One;
var localized string EnemiesVisible_Few;
var localized string EnemiesVisible_Many;
var localized string BonusesLabel;
var localized string PenaltiesLabel;
var localized string Targeted;
var localized string TargetFallback;
var localized string PlusValue;
var localized string MinusValue;
var localized string Unavailable;
var localized string PadBtnA;
var localized string PadBtnB;
var localized string PadBtnX;
var localized string PadBtnY;
var localized string PadBtnLeftStick;
var localized string PadBtnRightStick;
var localized string PadBtnDpadSides;
var localized string PadBtnBack;
var localized string PadBtnStart;
var localized string PadBtnLB;
var localized string PadBtnRB;
var localized string PadBtnLT;
var localized string PadBtnRT;
var localized string PadBtnL3;
var localized string PadBtnR3;
var localized string PadBtnDpadVert;
var localized string ControllerMapRowFormat;
var localized string NoLongerVisible;
var localized string AimUp;
var localized string AimDown;
var localized string NoFloorAbove;
var localized string NoFloorBelow;
var localized string Aiming;
var localized string ArrowsToAim;
var localized string AimValid;
var localized string PressAAgain;
var localized string PressEnterAgain;
var localized string NotFreeAiming;
var localized string NoCursor;
var localized string OnOwnTile;
var localized string BlastRadius_One;
var localized string BlastRadius_Few;
var localized string BlastRadius_Many;
var localized string WillEndTurn;
var localized string Yourself;
var localized string FriendlyFireWarning;
var localized string CiviliansInBlast;
var localized string NotAimedYet;
var localized string Checked;
var localized string Unchecked;
var localized string AmmoOf;
var localized string OutOfAmmo;
var localized string WalkLength;
var localized string BondLevel;
var localized string BonusLabel;
var localized string PenaltyLabel;
var localized string NoActionsLeft;
var localized string Actions_One;
var localized string Actions_Few;
var localized string Actions_Many;
var localized string Overwatch;
var localized string BriefEnemies_One;
var localized string BriefEnemies_Few;
var localized string BriefEnemies_Many;
var localized string BriefNoEnemies;
var localized string BriefReady;
var localized string BriefDone;
var localized string BriefUnable;
var localized string BriefUnit;
var localized string Arrived;
var localized string NoHackingScreen;
var localized string HackInProgress;
var localized string Hacking;
var localized string GambleStaysOn;
var localized string NoReward;
var localized string NothingUnlocked;
var localized string MissedLabel;
var localized string LeftRightChoose;
var localized string EnterToHack;
var localized string EscapeToCancel;
var localized string AToHack;
var localized string BToCancel;
var localized string NotOnAvengerGrid;
var localized string NoRoomSelected;
var localized string BeingCleared;
var localized string NeedsAttention;
var localized string StaffSlotsFilled;
var localized string ScientistSlotsFree;
var localized string EngineerSlotsFree;
var localized string SoldierSlotsFree;
var localized string PsiSlotsFree;
var localized string StaffSlotsFree;
var localized string UpgradeSlots;
var localized string GridRowColumn;
var localized string GridTopLeft;
var localized string GridTopMiddle;
var localized string GridTopRight;
var localized string GridUpperLeft;
var localized string GridFarLeft;
var localized string GridMiddleRight;
var localized string GridLowerRight;
var localized string NoGeoscape;
var localized string NothingOnMap;
var localized string NothingSelected;
var localized string SortingFrom;
var localized string SortingFromAvenger;
var localized string GeoHere;
var localized string Miles_One;
var localized string Miles_Few;
var localized string Miles_Many;
var localized string OriginGoneAvenger;
var localized string GeoNorth;
var localized string GeoSouth;
var localized string GeoEast;
var localized string GeoWest;
var localized string GeoNortheast;
var localized string GeoNorthwest;
var localized string GeoSoutheast;
var localized string GeoSouthwest;
var localized string RadioRelayBuilt;
var localized string ContactEstablished;
var localized string RadioRelayAvailable;
var localized string ContactAvailable;
var localized string NoContact;
var localized string SuppliesIncome;
var localized string MissionHere;
var localized string RegionsContacted;
var localized string RadioRelaysBuilt;
var localized string GeoCatRegions;
var localized string GeoCatMissions;
var localized string GeoCatScanSites;
var localized string GeoCatFacilities;
var localized string GeoCatFactions;
var localized string GeoCatContinents;
var localized string GeoEmptyRegions;
var localized string GeoEmptyMissions;
var localized string GeoEmptyScanSites;
var localized string GeoEmptyFacilities;
var localized string GeoEmptyFactions;
var localized string GeoEmptyContinents;
// A geoscape entry leads with what KIND of pin it is, in the game's own word where one exists (the
// mission and locked labels the screens use); GeoKindScanSite is OUR noun, since the game's only
// scan-site label is a verb. GeoKindMission and GeoLocked are emergency words for an empty game label. GeoAvengerHere and
// GeoScanning are states the pin draws as art alone (the landed Avenger, the animated scan button).
var localized string GeoKindScanSite;
var localized string GeoKindMission;
var localized string GeoLocked;
var localized string GeoAvengerHere;
var localized string GeoNothingToOpen;
var localized string GeoScanning;
// The geoscape clock, spoken when it starts or stops (src/geo_scanner.cpp, clock watch). The
// templates use the native {0} slot for the site or destination name.
var localized string ClockScanStarted;
var localized string ClockScanStopped;
var localized string ClockDeparting;
var localized string ClockDepartingTo;
// The landing, spoken when the tray comes back with the Avenger parked somewhere new (src/menu_navigator.cpp,
// Attach). ClockArrived leads the landing site's own pin; ClockArrivedAt names a site the tray does not hold.
var localized string ClockArrived;
var localized string ClockArrivedAt;
// Emergency only: the game's own refusal text (UIStrategyMap.m_strScanDisabled) is spoken first.
var localized string GeoScanUnavailable;
var localized string BondmateOnSquad;

var localized string BreaksConcealment;
var localized string Noise;
var localized string PathHazards;

var localized string HeightUp;
var localized string HeightDown;
var localized string FloorLevel;

var localized string Outside;
var localized string OnRoof;
var localized string InsideUFO;
var localized string InsideDropship;
var localized string InsideBuilding;
var localized string BuildingFloor;
var localized string BuildingFloorChanged;

// ---------------------------------------------------------------------------
// The object scanner
// ---------------------------------------------------------------------------

var localized string NoScanOrigin;
var localized string NothingToScan;

var localized string CatMarkers;
var localized string CatEnemies;
var localized string CatSquad;
var localized string CatLoot;
var localized string CatReinforcements;
var localized string CatCivilians;
var localized string CatHazards;
var localized string CatObjects;
var localized string CatTowers;
var localized string CatConnectors;
var localized string CatCover;
var localized string CatUnexplored;
var localized string CatExits;
var localized string CatPositions;

var localized string EmptyMarkers;
var localized string EmptyEnemies;
var localized string EmptySquad;
var localized string EmptyLoot;
var localized string EmptyReinforcements;
var localized string EmptyCivilians;
var localized string EmptyHazards;
var localized string EmptyObjects;
var localized string EmptyTowers;
var localized string EmptyConnectors;
var localized string EmptyCover;
var localized string EmptyUnexplored;
var localized string EmptyExits;
var localized string EmptyPositions;
var localized string EmptyGeneric;

var localized string SpottedBySquad;
var localized string Selected;
var localized string Reinforcements;
var localized string Tutorial;
var localized string TutorialVerb;
var localized string Objective;
var localized string ObjectiveNamed;
var localized string MarkedByAdvent;
var localized string Marked;
var localized string Used;
var localized string CanBeCarried;
var localized string TilesAcross_One;
var localized string TilesAcross_Few;
var localized string TilesAcross_Many;
// The noise indicator (X2Action_NoiseIndicator): the arrow a concealed squad is shown toward
// unseen movement. Direction words are the Geo* compass set; the distance only while the arrow is
// shorter than its cap, because past it the drawn length says nothing more.
var localized string NoiseHeard;
var localized string NoiseHeardNear;
var localized string NoiseFromNorth;
var localized string NoiseFromSouth;
var localized string NoiseFromEast;
var localized string NoiseFromWest;
var localized string NoiseFromNortheast;
var localized string NoiseFromNorthwest;
var localized string NoiseFromSoutheast;
var localized string NoiseFromSouthwest;
var localized string NoiseTiles_One;
var localized string NoiseTiles_Few;
var localized string NoiseTiles_Many;
var localized string TilesWide_One;
var localized string TilesWide_Few;
var localized string TilesWide_Many;
var localized string DetectsWithin_One;
var localized string DetectsWithin_Few;
var localized string DetectsWithin_Many;
var localized string UnexploredSpace;
var localized string PositionOf;
// The Positions ring (X2AccessPositionAdvisor): the clauses an entry adds after its cover word.
var localized string PosNotFlanked;
var localized string PosOutOfSight;
var localized string PosDropCovered;
var localized string PosDropOpen;
var localized string PosSeenCovered;
var localized string PosSeenOpen;
var localized string PosShots_One;
var localized string PosShots_Few;
var localized string PosShots_Many;
var localized string PosFlankShots;
var localized string PosHighGround;
// The go-there verb on an enemy: the label of a shooting spot, and the refusal when none exists.
var localized string PosShotOn;
var localized string NoShotSpot;
// NS-140: the soldier has one action, a move spends it; the spots offered are toward the enemy.
var localized string NoShotAfterMove;
// An enemy that left sight, listed from its last snapshot (NS-133): the name, then the phrase.
var localized string LastSeenEntry;
// The go-there verb's two move sets (NS-098): the line for a set with nothing in it, bare and
// naming the selection.
var localized string NoOneMoveSpot;
var localized string NoDashSpot;
var localized string NoOneMoveSpotFor;
var localized string NoDashSpotFor;
// LT+B with no dash spot but a one-move one: said ahead of that one-move spot.
var localized string NoDashSpotOneMove;
// Batch GB: a dash spot counts the enemies in sight (a dash leaves no action to shoot), and the
// controller first press on a free-aim ability names the press still owed.
var localized string PosInSight_One;
var localized string PosInSight_Few;
var localized string PosInSight_Many;
var localized string PressAToAim;

// The Chosen Avenger Defense's Mobile Power Generator, an XComInteractiveLevelActor whose
// FriendlyDisplayName Firaxis copy-pasted from the stronghold's sarcophagus. The game owns no noun
// for it anywhere but inside the objective SENTENCE, and a mod loc file under the map package's own
// name does not override the key (tried 2026-09-17, heard unchanged), so the word is ours.
var localized string ChosenADGeneratorName;
// The sound glossary (NS-094): the help page that opens it, then one entry per tone.
var localized string HelpSounds;
var localized string HelpPadSounds;
var localized string HelpSndSightGained;
var localized string HelpSndSightLost;
var localized string HelpSndHighWest;
var localized string HelpSndHighMid;
var localized string HelpSndHighEast;
var localized string HelpSndLowWest;
var localized string HelpSndLowMid;
var localized string HelpSndLowEast;
var localized string HelpSndWallNorth;
var localized string HelpSndWallSouth;
var localized string HelpSndWallEast;
var localized string HelpSndWallWest;
var localized string HelpSndFlanked;

// Destroyed cover (NS-023)
var localized string CoverDestroyed;
var localized string CoverDestroyedHere;
var localized string CountedName;

// Round 18 (batch GC): build mode closed, and a line break typed into a multiline text box.
var localized string BuildModeLeft;
var localized string TextInputNewLine;

// Round 19 (batch HA). A soldier-cycle key when no other soldier can act, and the tile sight clause
// said while the squad is concealed (an enemy with line of sight to the tile has not spotted anyone).
var localized string OnlyOneCanAct;
var localized string SeenByConcealed;

// Round 29 (NS-127). The tail of a long victim list, and the name of the two death explosions the
// game draws but never names.
var localized string AndMoreTargets;
var localized string AbilityExplosion;
var localized string BesideUnit;

// Round 29 (NS-129). The bleed-out status with the turns the unit flag draws beside it.
var localized string BleedOutTurns;

// Round 29 (NS-128). The fire an ability lit, where it is, and the end of a path in a hazard.
var localized string FireTiles_One;
var localized string FireTiles_Few;
var localized string FireTiles_Many;
var localized string FireAround;
var localized string PathEndsIn;

// Round 30 (NS-130). A damaged explosive prop that burns until a turn begins, then blows up.
var localized string ExplosiveObjectBurning;
var localized string ExplosiveBurning;
var localized string ExplosiveExploded;
var localized string InBlastRange;
var localized string BlastRangeNamed;

// NS-137. A pending two-turn attack (Psi Bomb, Dimensional Rift, Blazing Pinions): its cast line, who
// stands in its zone, and the move preview clause.
var localized string PendingBlast;
var localized string PendingBlastDone;
var localized string PendingBlastHolds;
var localized string InPendingZone;

// NS-138. The enemy extraction point: where the ADVENT transport lands to pick an enemy unit up.
var localized string EnemyExtraction;
var localized string PendingZoneNamed;
var localized string PendingZoneKind;

// ---------------------------------------------------------------------------
// Expansion
// ---------------------------------------------------------------------------

// One counted noun: the form PluralRule picks for N, with N filled in. A blank form falls through
// so a language file that filled only Many still speaks.
static function string Count(int N, string One, string Few, string Many)
{
	local string Template;

	switch (PluralForm(N))
	{
	case 0: Template = One; break;
	case 1: Template = Few; break;
	}
	if (Template == "")
		Template = Many;
	if (Template == "")
		Template = One;
	return Fill1(Template, N);
}

// 0 = One, 1 = Few, 2 = Many.
static function int PluralForm(int N)
{
	local int Tens, Units;

	N = Abs(N);
	if (default.PluralRule ~= "slavic")
	{
		Units = N % 10;
		Tens = N % 100;
		if (Units == 1 && Tens != 11)
			return 0;
		if (Units >= 2 && Units <= 4 && (Tens < 12 || Tens > 14))
			return 1;
		return 2;
	}
	return (N == 1) ? 0 : 2;
}

static function string Fill1(string Template, int A)
{
	return Expand(Template, A, 0, 0, "");
}

static function string Fill2(string Template, int A, int B)
{
	return Expand(Template, A, B, 0, "");
}

static function string Fill3(string Template, int A, int B, int C)
{
	return Expand(Template, A, B, C, "");
}

static function string FillS(string Template, string S)
{
	return Expand(Template, 0, 0, 0, S);
}

// A template that names two strings, for a phrase whose word order is the language's: a name and
// the state said about it. Every other Expand clears the second string again.
static function string FillS2(string Template, string S0, string S1)
{
	local XGParamTag Tag;

	if (Template == "")
		return "";
	Tag = XGParamTag(`XEXPANDCONTEXT.FindTag("XGParam"));
	if (Tag == none)
		return Template;
	Tag.IntValue0 = 0;
	Tag.IntValue1 = 0;
	Tag.IntValue2 = 0;
	Tag.StrValue0 = S0;
	Tag.StrValue1 = S1;
	Tag.StrValue2 = "";
	return `XEXPAND.ExpandString(Template);
}

// The game's own expander over its own shared tag object. Every slot a template may name is
// written, the unused ones cleared, so a stale value from another caller can never leak into a
// line of ours. A template with no tags comes back unchanged; an empty one stays empty.
static function string Expand(string Template, int A, int B, int C, string S)
{
	local XGParamTag Tag;

	if (Template == "")
		return "";
	Tag = XGParamTag(`XEXPANDCONTEXT.FindTag("XGParam"));
	if (Tag == none)
		return Template;
	Tag.IntValue0 = A;
	Tag.IntValue1 = B;
	Tag.IntValue2 = C;
	Tag.StrValue0 = S;
	Tag.StrValue1 = "";
	Tag.StrValue2 = "";
	return `XEXPAND.ExpandString(Template);
}
