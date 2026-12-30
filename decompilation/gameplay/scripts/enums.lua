-- enums.lua: the shared named constants for Shadowrun (Genesis) game logic.
-- Naming: PascalCase type + UPPER_SNAKE member. C++ mirror: enums.hpp (generated, `enum class`).
-- Every value cites its ROM address or RAM location. Logic code uses these names, never raw values.
local E = {}

-- Named outcomes exposed by the field host after it resolves the ROM's
-- signed package-run result. Gameplay rules consume these states, not a byte.
E.PackageRunStatus = {
    NONE = "none",
    HANDOFF_DUE = "handoff_due",
    PAYMENT_DUE = "payment_due",
}

-- ROM 0x227D0 bytes 08 C1 00 1A set bit 26; 0x22728 bytes
-- 08 81 00 1B clear bit 27; 0x226F6 bytes 08 81 00 1C clear bit 28.
E.FieldRouteFlagBit = {
    SCENE_20_ENTRY = 26,
    HOLLYWOOD_FALSE_NAME = 27,
    HOLLYWOOD_CLEARANCE_BADGE = 28,
}

E.FieldModePrompt = {
    NONE = "none",
    LITTLE_CHIBA_STORE = "little_chiba_store",
    ARES_EMPORIUM = "ares_emporium",
    MEDICINE_LODGE_FIRST_VISIT = "medicine_lodge_first_visit",
}

E.FieldLocationReturnAnchor = {
    NONE = "none",
    COLLISION_PROBE_LEAD = "collision_probe_lead",
} -- ROM 0xBC36 builds FFDF44; 0x2F32 restores it [C]
E.FieldLocationSceneOutcome = {
    NONE = "none",
    SAME_SCENE = "same_scene",
    SOURCE_DOOR_RETURN = "source_door_return",
    SCENE_CHANGE = "scene_change",
} -- field callback return at 0xB34 resumes redraw without 0x2F32/0x2FA4 [C]
E.FieldSceneTransitionPolicy = {
    NONE = "none",
    BUILDING_FADE = "building_fade",
}
E.FieldSceneTransitionVBlanks = {
    BUILDING_FADE = 34,
} -- 17 0x131C/0x12F6 passes, two 0x0BD2 waits per pass [C]
E.DialogueSource = {
    BUILDING_ENTRY = "building_entry",
    BUILDING_SERVICE = "building_service",
    BUILDING_EXIT = "building_exit",
    FIELD_NPC_CONTACT = "field_npc_contact",
    FIELD_EVENT = "field_event",
    FIELD_ACTIVITY = "field_activity",
    RANDOM_ENCOUNTER = "random_encounter",
    SCRIPTED_ENCOUNTER = "scripted_encounter",
    VID_PHONE = "vid_phone",
    RECRUITED_RUNNER = "recruited_runner",
    RUN_TARGET = "run_target",
    STORY_ACTIVITY = "story_activity",
    STORY_REWARD = "story_reward",
    PARTY_RECOVERY = "party_recovery",
    FIELD_MENU = "field_menu",
    TAXI = "taxi",
    CINEMATIC = "cinematic",
} -- Source identity for the common Lua dialogue opening framework.
E.DialogueSpeaker = {
    FIELD_NARRATOR = "field_narrator",
    HOLLYWOOD_CORRECTIONAL_GUARD = "hollywood_correctional_guard",
    HOLLYWOOD_CORRECTIONAL_SARGE = "hollywood_correctional_sarge",
} -- Field dialogue identities resolve through the shared speaker catalog.
E.DialogueTextProfile = {
    FIELD_MAIN_MENU = "field.main_menu",
    FIELD_WORLD_EVENT = "field.world_event",
} -- ROM 0xE43E..0xE478 selects the no-Datajack field message [C].
E.DialogueTransition = {
    NONE = "none",
    FADE = "fade",
}
E.DialogueTransitionFrames = {
    NONE = 0,
    MODAL_RETURN = 121,
    HAGGARD_BLACK_INTERVAL = 83,
} -- Haggard 0x20FA2, forced GPGX state r95.state.
E.DialogueExitBehavior = {
    NONE = "none",
    STAY = "stay",
    SOURCE_DOOR_RETURN = "source_door_return",
    SCENE_CHANGE = "scene_change",
    RETURN_TO_ACTIVITY_SOURCE = "return_to_activity_source",
}
E.DialogueInputLock = {
    NONE = "none",
    WORLD_ACTIVITY_FFE11C = "world_activity_ffe11c",
} -- ROM 0x1E2E0/0x1E2EC; same-pass decrement at 0x1DD94 [C]
E.DialogueInputLockFrames = {
    NONE = 0,
    WORLD_ACTIVITY = 60,
} -- 0x1E2EC writes 60; 0x1DD94 decrements per field service pass [C]
E.DialogueTextDelay = {
    NONE = 0,
    PEDESTRIAN_FIRST_TEXT_FRAME_22 = 21,
    CONTACT_FIRST_TEXT_FRAME_23 = 22,
    ILENE_FIRST_TEXT_FRAME_24 = 23,
} -- Measured contact-to-first-text offsets; evidence in progress_notes.md [C]
E.FieldLocationReturnFacing = {
    FACE_AWAY_FROM_ENTRY = "face_away_from_entry",
    PRESERVE_ENTRY = "preserve_entry",
} -- route policy; the D6!=0 path writes heading $8000 at ROM 0x09B8 [C]
E.FieldLocationMusicReturnPolicy = {
    NONE = "none",
    RESUME_SCENE_PROFILE = "resume_scene_profile",
} -- 0x2900/0x530EA restarts the returned field profile [C]

E.GhoulBounty = { MAX_DEFEATS = 20 } -- FFFBF0 is capped at twenty (0x559BC) [C]

-- +0x9E role/AI flags (doc 20 §2); REINFORCEMENT is set by the alarm spawner 0x1E0B8 [C]
E.SteerFlag = { TARGET_RIGHT = 0x01, TARGET_BELOW = 0x02, OVERSHOOT_X = 0x04, OVERSHOOT_Y = 0x08 }  -- +0xB1 [C]
E.CyberBit = { DATAJACK = 0, CYBEREYES = 1, HAND_RAZORS = 2, SPURS = 3, SMARTLINK = 4 }             -- +0x90 bit numbers (doc 04) [C]
-- Player hurt animation selected by 0xAFF2 from the directional C072 table.
E.PlayerHurt = {
    SELECTOR_BASE = 0x60,       -- C072 direction 0 selector [C]
    SELECTOR_STEP = 0x04,       -- C072 advances one word per direction [C]
    FRAME_COUNT = 2,            -- each kind-3 C072 list has header 0x8002 [C]
    FRAME_INCREMENT = 0x0300,   -- kind-3 C072 list increment [C]
    FRAME_PERIOD = 0x1000,      -- +0x1C initialized at 0x15132 [C]
    RENDER_PASSES = 11,         -- 0x5FDC/0x600E completes the two-frame list [C]
    SOUND_DELAY = 8,            -- 0xAFF2 stores +0xCE; 0xB07E counts it down [C]
}
E.ActorAnimation = {
    FRAME_INCREMENT = 0x0200, -- 0x5FDC advances C0A2/C0B2 +0x1A by 0x0200 [C]
    FRAME_PERIOD = 0x1000, -- C0A2/C0B2 +0x1C period consumed by 0x5FDC/0x600E [C]
} -- ROM 0xB1DC strike and 0xB330 runner-down selectors [C]
E.ActorAnimationMode = {
    ATTACK = "attack",
} -- typed field-player animation mode; ROM 0xB39A installs the C042 action pose [C]
E.PlayerWeaponAnimation = {
    C042_START_ELAPSED_UPDATES = 2,
} -- GPGX Stoker route frame 10263 is 30 updates from neutral at 10293 [C]
E.WorldTargetSelectionPolicy = {
    STANDARD = "standard",
    MARKER = "marker",
} -- ROM 0x1DC4C standard and special target scans [C]
E.WorldTargetSelectionMode = {
    DEAD_LINK_RETAINED = 0x0C,
} -- 0x1DE60..0x1DE70 skips the dead-bit test only for special mode 0x0C [C]

E.Posture   = { FULL_DEFENSE = 0, MEDIUM_DEFENSE = 1, NEUTRAL = 2, MEDIUM_OFFENSE = 3, FULL_OFFENSE = 4 }  -- +0x4D, names 0xD1A05 [C]
E.MeterSelection = { INACTIVE = 0, SELECTED = 1 }  -- posture/Force marker focus state, 0x10722/0x119CE [C]
E.ActorAttribute = { BODY = "body", WILLPOWER = "willpower" } -- semantic attributes used by combat rules; +0x77/+0x7C [C]
-- Lifecycle transitions requested by gameplay interactions.
E.ActorLifecycleEvent = {
    ESCORT_CONCLUDED = "escort_concluded",
}
E.MovementDirection = {
    NORTH = "north", NORTH_EAST = "north_east", EAST = "east",
    SOUTH_EAST = "south_east", SOUTH = "south",
    SOUTH_WEST = "south_west", WEST = "west", NORTH_WEST = "north_west",
}
E.ActorFacing = {
    NORTH = 0, NORTH_EAST = 1, EAST = 2, SOUTH_EAST = 3,
    SOUTH = 4, SOUTH_WEST = 5, WEST = 6, NORTH_WEST = 7,
} -- C062 walk list direction indices [C: 0xB6BA..0xB6DE]
E.SpriteFlip = { NONE = 0, HORIZONTAL = 1 } -- descriptor attribute 0x0800 [C: 0x600E]
E.FieldSpritePriority = { LOW = 0, HIGH = 1 } -- SAT attribute bit 15
-- Ordinary actor attributes leave it clear [C: 0x481E, 0x622C, 0x1D6738+0x2C]
E.MovementBearingDegrees = {
    [E.MovementDirection.NORTH] = 0,
    [E.MovementDirection.NORTH_EAST] = 45,
    [E.MovementDirection.EAST] = 90,
    [E.MovementDirection.SOUTH_EAST] = 135,
    [E.MovementDirection.SOUTH] = 180,
    [E.MovementDirection.SOUTH_WEST] = 225,
    [E.MovementDirection.WEST] = 270,
    [E.MovementDirection.NORTH_WEST] = 315,
} -- degrees clockwise from north; native boundary converts to field angles [C]
E.Scene = {
    BIG_RHINO = 11, -- Scene-11 booth conversation is Mortimer Reed [C: 0x1D5B0C]
    COUNCIL_ISLAND = 4, -- Council Island field map; Spirit Eyes record 96 [C: 0x15BDF6]
    DOWNTOWN_SEATTLE = 0, -- Scene-0 Icarus entrance record 53 at 0x0D57F0 [C]
    ICARUS_DESCENDING = 12, -- Scene-12 Caleb booth event 30 at 0x1D605E [C]
    MATCHSTICK = 18, -- Scene-0 record 48 event 2 selects byte 0x12 [C]
    PENUMBRA_DISTRICT = 3, -- Scene-3 Mitsuhama and Big Rhino records [C]
    SALISH_SHIDHE = 6, -- Scene-6 Owlfeather lodge record 193 [C]
    FEATHERED_SERPENT_LAIR = 47, -- Scene-47 event 25 at 0x1D54B0 [C]
    SCENE_7 = 7, -- ROM Scene-7 record 206 at 0x1B4592 routes to field Scene 13 [C]
    FIELD_SCENE_13 = 13, -- Scene-13 south-edge return records 9/10 [C: 0x1B3CE4/0x1B3CEE]
    CAVE_SCENE_44 = 44, -- Scene-45 room-5 north exit resolves to Scene 44 [C: 0x2CE0]
    CAVE_SCENE_45 = 45, -- Scene 6 west-exit route reached this cave scene [H]
    TARISLAR_TOMB = 54, -- ROM command 0xE4 at 0x24954 selects scene 54 [C]
    TARISLAR_TOMB_ANTECHAMBER = 55, -- Scene-55 antechamber entry callback at 0x1E2EC [C]
    HOLLYWOOD_CORRECTIONAL_INTERIOR = 20, -- Scene-2 event-0 row selects scene 20 [C: 0x172CDC]
    SINSEARACH_VILLAGE_GATE = 9, -- Scene-9 event 0 gate [C; guide-name crosswalk]
    STOKER_MOTEL = 2, -- Scene 2 trigger record 91 at 0x173138; prompt 0x1F65A [C]
    HOLLYWOOD_CORRECTIONAL = 2, -- Entry gate is in scene 2; cmd 0x65 at 0x2274A [C]
    JUMP_HOUSE = 13, WANDERER = 14, -- 0x1B3C06 / 0x1D5B52 scene profiles [C]
    RESOURCE_ACTIVITY_FIRST = 21, RESOURCE_ACTIVITY_LAST = 43,
    RESOURCE_ACTIVITY_21 = 21, RESOURCE_ACTIVITY_22 = 22,
    RESOURCE_ACTIVITY_23 = 23, RESOURCE_ACTIVITY_24 = 24,
    RESOURCE_ACTIVITY_25 = 25, RESOURCE_ACTIVITY_26 = 26,
    RESOURCE_ACTIVITY_27 = 27, RESOURCE_ACTIVITY_28 = 28,
    RESOURCE_ACTIVITY_29 = 29, RESOURCE_ACTIVITY_30 = 30,
    RESOURCE_ACTIVITY_31 = 31, RESOURCE_ACTIVITY_32 = 32,
    RESOURCE_ACTIVITY_33 = 33, RESOURCE_ACTIVITY_34 = 34,
    RESOURCE_ACTIVITY_35 = 35, RESOURCE_ACTIVITY_36 = 36,
    RESOURCE_ACTIVITY_37 = 37, RESOURCE_ACTIVITY_38 = 38,
    RESOURCE_ACTIVITY_39 = 39, RESOURCE_ACTIVITY_40 = 40,
    RESOURCE_ACTIVITY_41 = 41, RESOURCE_ACTIVITY_42 = 42,
    RESOURCE_ACTIVITY_43 = 43,
    LAST_ID = 55,
} -- 0x3232 scene table; resource placements 0x15..0x2B; 0x37 is last ROM scene [C]
E.Scene.FRIENDSHIP_RESTAURANT = 10 -- Scene-4 record 91 at 0x15BDC4 selects Scene 10 [C]
E.Scene.PUYALLUP_BARRENS = 1 -- Scene 1 owns Tarislar City Inn record 68 [C]

E.FieldTransitionContext = {
  SERPENT_LAIR_ENCOUNTER = 19, -- FFFC10=0x13 gates Scene-47 handler 0x53EFA [C]
  CAVE_ROOM_5 = 5, -- ROM trigger 0x1D4E4A selects room-5 north exit [C]
  CAVE_ROOM_7 = 7, -- ROM trigger 0x1D4E5E selects room-7 south exit [C]
}
E.FieldMode = {
  SERPENT_LAIR_ENCOUNTER = 8, -- ROM 0x53F1A profile/mode gate [C]
}
E.FieldDialogueRegisterFlagBit = {
  BIT_0 = 0, BIT_1 = 1, BIT_2 = 2, BIT_3 = 3,
} -- FFFC26 bit indices; Boris command 0x2B sets bit 1 [C]
E.RunnerFeatureFlagBit = {
  CYBERDECK_PRESENT = 0,
} -- FF018F bit 0 is the deck-present gate; Stoker payment sets it [C]

E.FieldActorContactHandler = {
    ORDINARY = "ordinary",
    WORLD_EFFECT = "world_effect",
    PENDING_WORLD_EFFECT = "pending_world_effect",
}
E.FieldActorContactAction = {
    START_ACTIVITY = "start_activity",
    ARAGORN_CONTACT = "aragorn_contact",
    ILENE_ACTIVITY = "ilene_activity",
    RANDOM_PEDESTRIAN_CONTACT = "random_pedestrian_contact",
    GENERIC_DIALOGUE = "generic_contact_dialogue",
} -- semantic outcomes for the shared 0xECCC actor-pair route [C]
E.FieldWorldEffectIndex = {
    ARAGORN_CONTACT = 4, -- Scene-34 actor list 0xA8AE requires FFF0C8 == 4 [C]
    RENRAKU_SAFE_MARKER = 5, -- ROM 0xEEB2 needs FFE12C == FFF0C8 for the 0xEE86 marker swap [C]
}

E.GenericFieldContact = {
    LOCATION_ID = "generic_field_contact",
    VARIANT_ALTERNATE = 2, -- Scene 10 with FFFBF9 == 6 [C: 0xED0E..0xED2A]
    VARIANT_STANDARD = 4, -- Scene 10 otherwise [C: 0xED0E..0xED1E]
    SIGNED_SELECTOR_NEUTRAL = 0, -- signed FFFC12 selects the base row [C: 0x21174]
    SIGNED_SELECTOR_HIGH_MINIMUM = 4, -- FFFC12 >= 4 selects row + 8 [C: 0x21174]
    ROW_OFFSET_DEFAULT = 0, -- FFFC12 in [0,3] [C: 0x21174]
    ROW_OFFSET_HIGH = 8, -- FFFC12 >= 4 [C: 0x21174]
    ROW_OFFSET_NEGATIVE = 0x0C, -- FFFC12 < 0 [C: 0x21174]
} -- data-driven response selector for generic bit-4 contacts
E.GenericFieldContactVariant = {
    GROUP_0 = 0, GROUP_1 = 1, GROUP_2 = 2, GROUP_3 = 3, GROUP_4 = 4,
    GROUP_5 = 5, GROUP_6 = 6, GROUP_7 = 7, GROUP_8 = 8, GROUP_9 = 9,
} -- 0xECCC -> 0xEEFE..0xEF07; Scene 10 selects groups 2/4 [C]
E.GenericFieldContactResponse = {
    SCENE_10_DEFAULT_NEUTRAL = "scene_10_default_neutral",
} -- 0xFE680 -> 0xFF12C -> 0x101E24 [C]

E.StokerMotelArrival = {
    RANDOM_BOUND = 100, -- 0x249C4 calls 0x0D3A with D1=100 [C]
    AMBUSH_MINIMUM_ROLL = 0x50, -- 0x249CE..0x249D2 [C]
    AMBUSH_ACTOR_COUNT = 3, -- ordered templates at 0x1D6E2A [C]
    AMBUSH_PROFILE_IDS = {
        "weenr2_k08_item01", "weenr1_k08_none00", "weenr1_k08_none00",
    }, -- 0x1D6E2A -> 0x1D66A4, 0x1D665A, 0x1D665A [C]
}
E.WorldEffectSequence = {
    -- This weighted encounter list is also called directly by 0x249C4.
    STOKER_MOTEL_AMBUSH = "scene2.world_effect.weenr2.then.weenr1.then.weenr1",
    HAGGARD_GATOR_SHAMAN_AND_BODYGUARDS =
        "haggard_man_gator_shaman_and_bodyguards",
    HAGGARD_TWO_BODYGUARDS = "haggard_man_two_bodyguards",
    PHANTASMAL_WATCHER_EYE_FIVERS_FOUR =
        "phantasmal_watcher_eye_fivers_four",
    PHANTASMAL_WATCHER_EYE_FIVERS_TWO =
        "phantasmal_watcher_eye_fivers_two",
    LONE_STAR_PATROL_ATTACK = "lone_star_patrol_attack", -- 0x23412 queues list 0x1D6FDC [C]
    LONE_STAR_PATROL_RUN_DETECTIVE =
        "lone_star_patrol_run_detective", -- 0x23782 queues list 0x1D6FE4 [C]
    LONE_STAR_PATROL_RUN_LONE12_AND_DETECTIVE =
        "lone_star_patrol_run_lone12_and_detective", -- 0x23782 queues list 0x1D6FE0 [C]
    FACTION_MAFIA_EYE_FIVERS = "faction_mafia_eye_fivers",
    FACTION_HALLOWEENERS = "faction_halloweeners",
    FIELD_ALARM_REINFORCEMENTS = "field_alarm_reinforcements", -- ROM list 0x1E20A [C]
    SECURITY_GUARD_STOP_ATTACK = "security_guard_stop_attack", -- 0x24402 forwards one 0x1D6A1C template from list 0x1D705C [C]
    HOLLYWOOD_CORRECTIONAL_FAILED_SHOT_GUARDS =
        "hollywood_correctional_failed_shot_guards", -- 0x2277A loads list 0x1D6FEC with D0=1 [C]
    FRAG_GRENADE_BAR_FIGHT = "frag_grenade_bar_fight", -- 0x22250 loads list 0x1D6ED8 with D0=1 [C]
} -- ROM lists 0x1D6E2A, 0x1D7010, 0x1D7038, 0x1D704C, 0x1D7050, 0x1D705C, and 0x1E20A [C]
E.WorldEffectSequenceActorCount = {
    HOLLYWOOD_CORRECTIONAL_FAILED_SHOT_GUARDS = 3, -- valid templates at 0x1D6FEC, 0x1D6FF0, 0x1D6FF4 [C]
    FRAG_GRENADE_BAR_FIGHT = 3, -- 0x1D6ED8: 0x1D657C, 0x1D665A, 0x1D6738 [C]
}
E.WorldEffectPlacementPolicy = {
    SCREEN_EDGE_CANDIDATES = "screen_edge_candidates",
    MAP_DERIVED_CANDIDATES = "map_derived_candidates",
} -- 0x1E216 dispatches D0=0 to 0x1E302 and nonzero D0 to 0x1E40C [C]
E.FieldSafe = {
    PROJECTED_EVENT = 0x1A, -- 0xB7B8 routes event 0x1A through 0x16760/0x20C90 [C]
    RENRAKU_SCENE = 0x28, -- 0x540D6 safe handler checks FFFBF8 [C]
    FUCHI_ENTRY_SCENE = 0x03, -- 0x54152 arms FFE187 from scene 3/event 2 [C]
    FUCHI_ENTRY_EVENT = 0x02,
}
E.RunnerContinuation = { IDLE = "idle" } -- first-aid return state; host maps it to the native continuation [C]
E.RunnerMeter = {
    PHYSICAL = "physical", -- live runner +0x4C [C]
    MENTAL = "mental",     -- live runner +0x9C [C]
} -- field service tests both meters at 0xA912..0xAA02 [C]
E.CombatPhase = { NONE = 0, ATTACK_ANIM = 1, APPROACH = 2, HOLD = 3 }               -- FFDFE0 [C]

-- Shared 0xABFC / 0xD7EA delay calculation. D0=0 is unchanged, D0=2 doubles,
-- and every other nonzero D0 is signed-halved; D7EA scans +0x90 bits 12..14
-- in priority order and 0xABFC clamps the result to 0x0F. [C]
-- Source callers use only 0, 1, and 2 [C].
E.ActionDelayMode = { NORMAL = 0, HALF = 1, DOUBLE = 2 } -- 0xABFC D0 modes [C]
E.ActionDelay = { BASE = 0x6A, FACTOR_STEP = 4, MINIMUM = 0x0F }                -- 0xABFC [C]
E.ActionDelayModifier = {
    NONE = 0, FACTOR_BONUS_4 = 4, FACTOR_BONUS_8 = 8,
    FACTOR_BONUS_12 = 12,
}
E.ActionDelayCapability = {
    FACTOR_BONUS_4 = 0x1000,
    FACTOR_BONUS_8 = 0x2000,
    FACTOR_BONUS_12 = 0x4000,
} -- +0x90 flags scanned by 0xD7EA in that priority order [C]
E.ActionMovementLockoutKind = { WEAPON = "weapon", SPELL = "spell" }
E.ActionMovementLockoutPasses = {
    WEAPON = 30, -- GPGX C042: pose completes on action frame 30 [C: 0xB39A, 0x5FDC, 0x600E]
    SPELL = 58, -- GPGX C082: movement continuation resumes after pass 58 [C: 0xAF7C, 0xAFAE, 0xAFE2]
} -- measured behavior-service passes; distinct from the +0xDC gate

-- Stable host presentation-profile IDs. Source sprite selectors are translated
-- in the native adapter and never become Lua actor state.
E.ActorVisualProfile = {
    FIELD_RUNNER = "field_runner",
    ORK_BANDERSNATCH = "ork_bandersnatch",
    HUMAN_GUARD = "human_guard",
    ELVEN_MAGE = "elven_mage",
    GHOUL_EYE_FIVER = "ghoul_eye_fiver",
    YAKUZA_WEENR = "yakuza_weenr",
    VAMPIRE_GATOR_SHAMAN = "vampire_gator_shaman",
    LONE_STAR_MAGE = "lone_star_mage",
    PEDESTRIAN_RAT_SHAMAN = "pedestrian_rat_shaman",
    HELL_HOUND = "hell_hound",
    GARGOYLE = "gargoyle",
    WENDIGO = "wendigo",
    THON = "thon",
    HIT_SPARK = "hit_spark",
}
-- Frame count/rate come from data/actor_anim_lists.lua kind 1 (list 0x7330).
E.HitSpark = {
    SELECTOR = 0x0004, -- child +0x16 at 0xB2BC [C]
    PALETTE_ATTRIBUTES = 0x2000, -- child +0x2C at 0xB2E4 [C]
    TARGET_Y_OFFSET = 0x0010, -- target Y adjustment at 0xB2DC [C]
    RANGE_LIMIT = 0x0200, -- linked strike range gate at 0x15C58 [C]
    FINISHED_SELECTOR_BIT = 0x8000, -- finite selector bit set by 0x600E [C]
}
-- Item codes (= +0x57 for weapons, = inventory byte); records 0xD4540 + 0x30*(code-1) (doc 08) [C]
E.ItemId = {
    NONE = 0x00, STREETLINE_SPECIAL = 0x01, MODEL_101T = 0x02, AMERICAN_L36 = 0x03, SECURITY_500 = 0x04,
    WARHAWK = 0x05, MAX_POWER = 0x06, PREDATOR = 0x07, AK97 = 0x08, HK227S = 0x09, MACH22 = 0x0A,
    ALLEGIANCE = 0x0B, ROOMSWEEPER = 0x0C, FRAG_GRENADE = 0x0D, SCATTER_GRENADE = 0x0E,
    CONCUSSION_GRENADE = 0x0F, MEDKIT = 0x10, STIM_PATCH = 0x11, TRAUMA_PATCH = 0x12, FETISH = 0x13,
    MAGLOCK_PASSKEY = 0x14, ELECTRONIC_KIT = 0x15, SMART_GOGGLES = 0x16,
    -- 0x17..0x32 names from the record strings at 0xD4540 + 0x30*(code-1) [C].
    ENCHANTED_DAGGER = 0x17, POWER_FOCUS = 0x18,
    FLAME_DART_FOCUS = 0x19, FLAME_BOLT_FOCUS = 0x1A, HELLBLAST_FOCUS = 0x1B, INVISIBILITY_FOCUS = 0x1C,
    SLEEP_FOCUS = 0x1D, STINK_FOCUS = 0x1E, SUPER_BARRIER_FOCUS = 0x1F, MANA_ZAP_FOCUS = 0x20,
    MANA_BLAST_FOCUS = 0x21, MANA_STORM_FOCUS = 0x22, ROCKSKIN_FOCUS = 0x23, HEAL_WOUNDS_FOCUS = 0x24,
    CONFUSION_FOCUS = 0x25, BARRIER_FOCUS = 0x26, PROTECTION_TALISMAN = 0x27, COMBAT_SENSE_SPELL_LOCK = 0x28,
    RAT_TOTEM = 0x29, GATOR_TOTEM = 0x2A, BEAR_TOTEM = 0x2B,
    ARMOR_VEST = 0x2C, ARMOR_CLOTHING = 0x2D, ARMOR_JACKET = 0x2E, VEST_WITH_PLATES = 0x2F,
    LINED_DUSTER = 0x30, LIGHT_COMBAT_ARMOR = 0x31, HEAVY_COMBAT_ARMOR = 0x32,
}
E.EntityEffectSpawn = {
    FIRST_ITEM_CODE = E.ItemId.FRAG_GRENADE,
    LAST_ITEM_CODE = E.ItemId.CONCUSSION_GRENADE,
    ANIMATION_COUNTER_MASK = 0x07FF, -- 0x1564A [C]
    ANIMATION_WINDOW_END = 0x003C, -- 0x1564E..0x15652 [C]
    MAX_TRAVEL_DISTANCE = 0x0BE0, -- 0x157CA..0x157D2 [C]
    DEFAULT_DISTANCE_STEPS = 0x00B4, -- 0x156D0 [C]
    LIFETIME_PASSES = 0x0013, -- 0x156B8 [C]
    MOVEMENT_SCALE = 0x2000, -- 0x1568E [C]
    INITIAL_MOVEMENT_OFFSET = -0x0500, -- 0x156BE [C]
    VERTICAL_VELOCITY = 0xF400, -- 0x156C4 [C]
    BEHAVIOR_TYPE = 0x02, -- 0x156CA [C]
    BEHAVIOR = "thrown_item_effect",
}
E.CombatTuning = {
    DEFAULT_ACTION_DIFFICULTY = 4, -- 0x55B16 initial threshold [C]
    DEFAULT_ACTION_TRIAL_COUNT = 6, -- 0x55B16 bounded six-sided rolls [C]
    DEFAULT_ACTION_CONTINUATION_DIFFICULTY = 6, -- 0x55B54 -> 0x559BC [C]
    DEFAULT_ACTION_VALUE = 2, -- 0x55B54 seeds the 0x559BC continuation [C]
    ACTION_VALUE_MAX = 10, -- 0x559F0 clamp [C]
    MINIMUM_ACTION_DIFFICULTY = 2, -- 0x55CAA/0x55D12 clamp [C]
    MELEE_BASE_DAMAGE = 3, -- 0x55CBE adds three before armor [C]
    POSTURE_STEP_PERCENT = 25, -- ROM 0x55F2A bytes C6 FC 00 19 [C]
}
E.HollywoodGateAttack = {
    ROLL_DIFFICULTY = 6, -- ROM 0x22764 bytes 38 3C 00 06 [C]
    MINIMUM_ENTRY_SUCCESSES = 3, -- ROM 0x2276E bytes 0C 39 00 03 00 FF F0 DD [C]
    EASY_AMBUSH_SUCCESSES = 5, -- ROM 0x227B8 bytes 0C 39 00 05 00 FF F0 DD [C]
}
E.CyberwareMask = {
    CYBEREYES = 0x0002, -- raw 0x0002: cyberware word bit 1 [C]
    HAND_RAZORS = 0x0004, -- raw 0x0004: cyberware word bit 2 [C]
    SPURS = 0x0008, -- raw 0x0008: cyberware word bit 3 [C]
    SMARTLINK = 0x0010, -- raw 0x0010: cyberware word bit 4 [C]
}
E.CommandStatusAction = {
    EMPTY_HAND = "empty_hand",
} -- ROM 0x111E8 selects D1A7E when +0x57 is zero [C]
E.CommandStatusDamage = {
    STUN = "stun",
} -- ROM 0x12EAE selects D1AA5 for a zero action without hand cyberware [C]
E.CommandStatusArmor = {
    NONE = "none",
} -- ROM 0x11352 selects D1F45 when runner +0x76 is zero [C]
E.CommandStatusDamageBar = {
    HAND_RAZORS = 0, STUN = 1,
} -- ROM 0x12EAE selects 0xCF84C row 0 or 1 from +0x90 bits 2/3 [C]
E.CommandPowerLabel = {
    MEAGER = 0, MINOR = 1, VERY_LOW = 2, LOW = 3,
    VERY_LIGHT = 4, LIGHT = 5, MEDIUM = 6, MEDIUM_HIGH = 7,
    HIGH = 8, BRUTAL = 9, SEVERE = 10, MASSIVE = 11, INCREDIBLE = 12,
} -- D1F5E has thirteen 12-byte labels; 0x13094..0x130A8 clamps its row [C]
E.CommandPowerCyberwareBonus = {
    { mask = 0x0020, value = 1 }, { mask = 0x0040, value = 2 },
    { mask = 0x0080, value = 3 }, { mask = 0x0100, value = 4 },
} -- ROM 0x13060..0x13080 adds the first set bit in +0x90 bits 5..8 [C]
E.WeaponDamageEffect = {
    LIGHT = 1, MEDIUM = 3, HEAVY = 6,
} -- D4540 +0x25 resolved by 0x166AD4 [C]
E.WeaponDamageBar = {
    LIGHT = 0, MEDIUM = 1, HEAVY = 2,
} -- ROM 0x13084..0x13090 selects the corresponding damage table row [C]
E.CombatInteractionFlag = {
    NO_COVERAGE_DIFFICULTY_BONUS = 0x80, -- raw 0x80: prevents the +4 condition adjustment [C value, H flag name]
    DEFENSE_DIFFICULTY_REDUCTION = 0x20, -- raw 0x20: subtracts two in defense_modifier [C value, H flag name]
}
E.WeaponClass = { LIGHT_PISTOL = 0, HEAVY_PISTOL = 1, SMG = 2, SHOTGUN = 3, THROWN = 4 }  -- grouping of 0x15318 rows [C]
E.WeaponSlot  = { NONE = 0x7F }                                                     -- +0x56 [C]
-- note [C]: 0x13B00 compares against 0x0D, so grenades (0x0D-0x0F) are NOT picked by switch_to_weapon.
E.FIRST_NON_WEAPON = E.ItemId.FRAG_GRENADE

E.Pickup = { CLIPS_FLAG = 0xC000, NUYEN_FLAG = 0x8000, GARGOYLE_HORN = 0x64, HOUND_PELT = 0x65 }  -- 0x133A6 [C]
-- Stable content identities used by gameplay. The host maps these IDs to the
-- legacy group-item save representation; Lua never addresses its bit positions.
E.GroupItemId = {
    PROTOTYPE_CYBERHEART = "prototype_cyberheart",
    INDIAN_LANDS_VISA = "indian_lands_visa",
    FEATHERED_SCALE = "feathered_scale",
    HELL_HOUND_PELT = "hell_hound_pelt",
    GARGOYLE_HORN = "gargoyle_horn",
    GIFT_LADY_GILLIAN = "gift_lady_gillian",
    GIFT_RED_BUFFALO_WOMAN = "gift_red_buffalo_woman",
    LANDMARK_MAP = "landmark_map",
    MAP_OVERLAY = "map_overlay",
    CURRENT_RUN_PACKAGE = "current_run_package",
    SECURITY_PASS = "security_pass",
    WEAPON_PERMIT = "weapon_permit",
    EYE_FIVER_EAR_CUFF = "eye_fiver_ear_cuff",
    HALLOWEENER_PATCH = "halloweener_patch",
    ORK_ARMBAND = "ork_armband",
}

-- Spell types: spell record = item 0x33 + type; held weapon_code = type + 1 [C]
E.SpellType = { FLAME_DART = 0, FLAME_BOLT = 1, HELLBLAST = 2, INVISIBILITY = 3, SLEEP = 4, STINK = 5,
                SUPER_BARRIER = 6, MANA_ZAP = 7, MANA_BLAST = 8, MANA_STORM = 9, ROCKSKIN = 10,
                HEAL_WOUNDS = 11, CONFUSION = 12, BARRIER = 13 }
E.SPELL_ITEM_BASE = 0x33
-- Live action codes in +0x57 use the one-based D4EA0 row index. 0x15830
-- sends codes 7 and 14 to the field-barrier branch at 0x49A2 [C].
E.SpellActionCode = {
    FLAME_DART = 1,       -- +0x57=0x01 / D4EA0 row 0 [C]
    FLAME_BOLT = 2,       -- +0x57=0x02 / D4EA0 row 1 [C]
    HELLBLAST = 3,        -- +0x57=0x03 / D4EA0 row 2 [C]
    INVISIBILITY = 4,     -- +0x57=0x04 / D4EA0 row 3 [C]
    SLEEP = 5,            -- +0x57=0x05 / D4EA0 row 4 [C]
    STINK = 6,            -- +0x57=0x06 / 0x1588C [C]
    SUPER_BARRIER = 7,    -- +0x57=0x07 / 0x15830 [C]
    MANA_ZAP = 8,         -- +0x57=0x08 / D4EA0 row 7 [C]
    MANA_BLAST = 9,       -- +0x57=0x09 / D4EA0 row 8 [C]
    MANA_STORM = 10,      -- +0x57=0x0A / D4EA0 row 9 [C]
    ROCKSKIN = 11,        -- +0x57=0x0B / D4EA0 row 10 [C]
    HEAL_WOUNDS = 12,     -- +0x57=0x0C / D4EA0 row 11 [C]
    CONFUSION = 13,       -- +0x57=0x0D / 0x1589C [C]
    BARRIER = 14,         -- +0x57=0x0E / 0x15830 [C]
}
E.SpellEffectCallbackMode = {
    DIRECT_PHYSICAL_CLEAR = "direct_physical_clear",
} -- 0x5152's FFE186==3 target-meter branch bypasses 0x55B78 [C]
E.SpellEffectCallbackTargetFact = {
    FLAME_BOLT_DIRECT_CLEAR_SUPPRESS = "ai_runner", -- target +0x10 bit 3 at 0x519A [C]
}
E.SpellEffectKind = {
    NONE = 0,              -- 0x00 / 0x1584C returns when +0xA2 is zero [C]
    FIELD_BARRIER = 1,     -- 0x01 / 0x15830 -> 0x49A2 [C]
}
E.SpellTuning = {
    FIELD_BARRIER_TICKS_PER_SUCCESS = 0x0190, -- 0x49F2 / 0x4ADC [C]
}
-- Item kinds (repo items.lua kind names, verified against record 0xD4540 contents; doc 08) [C]
E.ItemKind = { FIREARM = 1, GRENADE = 2, MEDICAL_KIT = 3, STIM_PATCH = 4, TRAUMA_PATCH = 5, FETISH = 6, PASSKEY = 7,
               ELECTRONIC_KIT = 8, SMART_GOGGLES = 9, ENCHANTED_DAGGER = 10, POWER_FOCUS = 11, SPELL_FOCUS = 12,
               TALISMAN = 13, SPELL_LOCK = 14, TOTEM = 15, ARMOR = 16 }
E.Shop = { WEAPONS_WORLD = 0, ARES_WEAPON_EMPORIUM = 1, CRIME_MALL = 2, MEDICINE_LODGE = 3, RIANNONS = 4,
           MERLINS_LORE = 5, MICROTRONICS = 6, WIRE_MASTERS = 7, LITTLE_CHIBA = 8, DR_BOBS = 9,
           COUNCIL_ISLAND_HOSPITAL = 10, SEATTLE_GENERAL_HOSPITAL = 11 }   -- FFF0B6, names 0x1AAB50 [C]

-- Weapon accessories: +0x6E bit = 1 << index (0x5719C); names 0x1AAE0C; prices 0x1AAE8C [C]
E.Accessory = { SMARTGUN = 0, SILENCER = 1, SOUND_SUPPRESSOR = 2, LASER_SIGHT = 3, GAS_VENT_2 = 4, GAS_VENT_3 = 5 }
E.AccessoryMask = { SILENCED = (1 << 1) | (1 << 2) }    -- Silencer | Sound Suppressor (fire_shot 0x15200) [C]

E.SoundId = {   -- played through 0x530DE (doc 10) [C]
    SHOT_LIGHT_PISTOL = 0x1C, SHOT_HEAVY_PISTOL = 0x51, SHOT_SMG_OR_THROWN = 0x1E, SHOT_SHOTGUN = 0x1D,  -- 0x15318
    SHOT_SILENCED = 0x3F, SHOT_SILENCED_SMG_OR_THROWN = 0x4A,                                            -- 0x15336
    RELOAD_OR_EMPTY = 0x4B, ALARM = 0x30, PICKUP = 0x24,
    MATRIX_NO_ALERT = 0x54, MATRIX_PASSIVE_ALERT = 0x53,
    MATRIX_ACTIVE_ALERT = 0x52, -- 0x19904 change-gated Matrix alert status sound
    MATRIX_SYSTEM_SEARCH = 0x36, -- 0xE204 System Search feedback
    -- [H] repo-named (pre-module actor_ai.lua), not yet traced to a ROM table:
    TARGET_HEADING = 0x4D, TARGET_HEADING_ALT = 0x4E, PROJECTILE_IMPACT = 0x3C,
    -- Remaining rendered sequence ids (doc 10 §5). Names follow the caller;
    -- [H] where only the caller region is known.
    -- YM DAC sample effects (Timer A paced, 0x02B9 wait); silent until the
    -- offline extractor modelled the YM timers. Callers not traced yet [H].
    DAC_SAMPLE_19 = 0x19, DAC_SAMPLE_1B = 0x1B, DAC_SAMPLE_2C = 0x2C, DAC_SAMPLE_2D = 0x2D,
    DAC_SAMPLE_2E = 0x2E, DAC_SAMPLE_2F = 0x2F,
    DAC_SAMPLE_40 = 0x40, -- 0xB03E kind 3 player C072 hurt cue [C]
    DAC_SAMPLE_41 = 0x41,
    DAC_SAMPLE_42 = 0x42, DAC_SAMPLE_43 = 0x43, DAC_SAMPLE_44 = 0x44, DAC_SAMPLE_45 = 0x45,
    DAC_SAMPLE_46 = 0x46, DAC_SAMPLE_47 = 0x47, DAC_SAMPLE_48 = 0x48, DAC_SAMPLE_49 = 0x49,
    DAC_SAMPLE_4F = 0x4F, DAC_SAMPLE_56 = 0x56, DAC_SAMPLE_57 = 0x57, DAC_SAMPLE_58 = 0x58,
    DAC_SAMPLE_59 = 0x59, DAC_SAMPLE_5A = 0x5A,
    FIELD_EFFECT_16 = 0x16,          -- boot intro stops it via 0x530D2 at 0x5D7F6/0x5D80E [C]; ordinary FF 10 start [H role]
    MATRIX_NODE_14 = 0x14, MATRIX_NODE_15 = 0x15, MATRIX_NODE_17 = 0x17,   -- 0x1B5BC-0x1CB90 node actions [H per id]
    MATRIX_18 = 0x18,                -- 0x18584/0x185C8/0x1A482/0x1A674 [C sites]
    DECK_TICK_1F = 0x1F, DECK_TICK_20 = 0x20, DECK_TICK_21 = 0x21,         -- table 0x17D62 via 0x17CC8 [C]
    DECK_TICK_22 = 0x22, DECK_TICK_23 = 0x23,
    MATRIX_PROGRAM_26 = 0x26, MATRIX_PROGRAM_27 = 0x27, MATRIX_PROGRAM_28 = 0x28,   -- 0x1B5BC-0x1CB90 [H per id]
    MATRIX_PROGRAM_2A = 0x2A, MATRIX_PROGRAM_2B = 0x2B,
    MENU_COMMAND_29 = 0x29,          -- 0x26A0C [C site, role unknown]
    SPELL_EFFECT_31 = 0x31, SPELL_EFFECT_32 = 0x32, SPELL_EFFECT_33 = 0x33,  -- spell table 0x4946 [C]
    SPELL_EFFECT_34 = 0x34, SPELL_EFFECT_35 = 0x35,
    SPELL_EFFECT_36 = 0x36, -- action-effect table 0x4946 selects this for spell code 13 [C]
    SPELL_EFFECT_37 = 0x37,
    SPELL_EFFECT_38 = 0x38, SPELL_EFFECT_39 = 0x39, SPELL_EFFECT_3A = 0x3A,
    FIELD_3B = 0x3B,                 -- 0x49A2 -> 0x4AA4 field barrier [C]
    UNUSED_3D = 0x3D, UNUSED_3E = 0x3E, UNUSED_50 = 0x50,                   -- no caller found (doc 10 §5 re-scan) [H]
    MELEE_SWING = 0x4C, MELEE_SWING_ALT = 0x55,   -- 0xB1DC: 0x4C, or 0x55 when actor +0x0E == 0x0C [C mechanism]
    DECK_JINGLE = 0x5B,              -- 0x1763A deck-screen jingle; stopped at 0x1764C [C]
    SEGA_LOGO_SHOCK = 0x5C,          -- 0x5D832 [C]
    SHADOWRUN_LOGO_REVEAL = 0x5D,    -- 0x1E60 [C]
}
E.TitleCircuitLight = { PRE_TITLE_PHASE_COUNT = 8, PHASE_COUNT = 7, ACTIVE_COMPLETION_STATE = 2, TITLE_ENTRY_COUNTDOWN = 2, COUNTDOWN_RELOAD = 4 } -- 0x5D8BA / 0x2634 [C]
E.TitleLoopService = { EXIT_PALETTE_PASSES = 17, VBLANKS_PER_PASS = 2, MODE_ENTRY_AUDIO_COMMAND = 20, MODE_ENTRY_AUDIO_TRANSACTIONS = 6, VBLANKS_PER_TRANSACTION = 3 } -- 0x131C/0x1342; 0x075E -> 0x53126 [C]
E.ScreenEffectKind = {
    LINE_SCROLL_REVEAL = "line_scroll_reveal",
    PALETTE_FADE = "palette_fade",
}
E.ScreenEffectStatus = { ACTIVE = "active", FINISHED = "finished" }
E.ScreenEffectFadeDirection = { OUT = "out", IN = "in" }
E.ScreenEffectPrng = {
    MULTIPLIER = 0x20E5,
} -- [C] 0x0D44 advances the shared 16-bit source random state.
E.PreTitleLogoReveal = {
    START_COUNTER = 0x41, -- 0x5D75A initializes FFDD2A [C]
    DURATION_VBLANKS = 337, -- 0x5D77C/0x5D852 DBF around the VBlank loop [C]
    COUNTER_STEP_CADENCE = 2, -- 0x5D7D2..0x5D802 [C]
    FIRST_REVEAL_COUNTER = 54, -- GPGX e_00240 [C]
    FULL_REVEAL_COUNTER = 17, -- GPGX e_00314 [C]
    INITIAL_VISIBLE_ROWS = 9,
    SHIMMER_TAIL_ROWS = 8,
    MAX_LINE_OFFSET = 31, -- 0x5DAC4 masks each 0x0D44 sample to five bits [C]
    LOGO_LEFT = 104,
    LOGO_TOP = 80,
    LOGO_WIDTH = 96,
    LOGO_HEIGHT = 32,
    SHIMMER_PHASE_COUNT = 6,
    STAGE_HIDDEN = 0,
    STAGE_REVEAL = 1,
    STAGE_COMPLETE = 2, STROBE = { COUNTDOWN_RELOAD = 4, PHASE_COUNT = 8, DIRTY_PALETTE = 0x01, FIGURE_FADE_STEPS = 7, COLORS = { 0x0080, 0x0060, 0x0040, 0x0020, 0, 0, 0, 0, 0x0080, 0x0060, 0x0040, 0x0020, 0, 0, 0 }, HORIZONTAL_LINE_COUNT = 224, HORIZONTAL_SCROLL_SHIFT = 5, HORIZONTAL_SCROLL_MASK = 0x1F },
} -- [C] ROM 0x5D746 reveal timing; 0x5D8BA selects the sliding window at 0x5DCE6, while 0x5B2E2 steps figure colors toward black.
  -- docs/ghidra/visual-audits/boot-sega-logo-reveal.md.
E.OpeningOrcSequence = { HIT_PALETTE_STAGE = 5, FIRST_FADE_STAGE = 6, CENTER_CLEAR_STAGE = 12 } -- [C] 0x5A124/0x5A146 white; 0x5A16E fade; 0x5A1B4/0x5A1BE center clear.
E.OpeningOrcPaletteMode = {
    SOURCE = 0,
    HIT_WHITE = 1,
    FADE = 2,
    CLEARED = 3,
}
E.OpeningTailRotor = { FIRST_PALETTE_ENTRY = 17, PHASE_COUNT = 3, ROTATE_INTERVAL = 8, INITIAL_PHASE = 0 } -- [C] 0x5B08E rotates shared airport CRAM entries 17..19 every eight VBlanks; 0x5B1B6 uses the line for the landed sprite.
E.TitleIntroPersistentAction = { PLAY_AUDIO = 1, STAGE_TRANSITION = 2, REPEATED_STAGE = 3, SET_ANCHOR = 4, FINAL_OVERLAY = 5 }; E.TitleIntroPersistentOutcome = { NO_OP = 0, PHASE = 1, TRANSITION = 2, REPEATED = 3, FINAL = 4 }; E.TitleIntroPersistent = { PHASES = { { SPRITE = 1, DELAY = 60 }, { SPRITE = 2, DELAY = 36 }, { SPRITE = 1, DELAY = 60 }, { SPRITE = 2, DELAY = 24 } }, COMPLETION_STAGE = 12, TRANSITION_STAGE = 4, ANCHOR_STAGE = 9, STAGE_DELAY = 9, WORD_MODULUS = 0x10000, TRANSITION_AUDIO = 0x2F, TRANSITION_COLOR_LINE = 1, TRANSITION_COLOR = 0x0EEE, ANCHOR_X = 0x0182, ANCHOR_Y = 0x00E2, FINAL_DESTINATION = 0x03B8, FINAL_COLUMNS = 9, FINAL_ROWS = 8, SPRITE_X = 0x0178, SPRITE_Y = 0x00D1, SPRITE_PALETTE_FLAGS = 0x2000 } -- [C] 0x5A244 resets and 0x5A252 advances this sequence.
E.TitleIntroScheduleAction = { NONE = 0, TIME_RECORD = 1, PLACE_RECORD = 2, TEAM_RECORDS = 3, FOCUS_OUTLINE = 4, FOCUS_HOLD_COMPLETE = 5, STAGE2_STORY_RECORDS = 6 }; E.TitleIntroScheduleKind = { OPENING = 1, STAGE2 = 2 }; E.TitleIntroSchedule = { [E.TitleIntroScheduleKind.OPENING] = { { DELAY = 0x003C, ACTION = E.TitleIntroScheduleAction.TIME_RECORD }, { DELAY = 0x0078, ACTION = E.TitleIntroScheduleAction.PLACE_RECORD }, { DELAY = 0x00B4, ACTION = E.TitleIntroScheduleAction.TEAM_RECORDS }, { DELAY = 0x00F0, ACTION = E.TitleIntroScheduleAction.FOCUS_OUTLINE }, { DELAY = 0x000F, ACTION = E.TitleIntroScheduleAction.FOCUS_HOLD_COMPLETE } }, [E.TitleIntroScheduleKind.STAGE2] = { { DELAY = 1, ACTION = E.TitleIntroScheduleAction.STAGE2_STORY_RECORDS } } }; E.TitleIntroLateBatch = { MIDDLE = 1, CENTER = 2, LATE = 3, SCROLL = 4 } E.TitleIntroLate = { TEXT = { [E.TitleIntroLateBatch.MIDDLE] = { DESTINATIONS = { 0x2186, 0x2286, 0x2386 }, PALETTE = 0xE000 }, [E.TitleIntroLateBatch.CENTER] = { DESTINATIONS = { 0x2186, 0x2286, 0x2386 }, PALETTE = 0xE000 }, [E.TitleIntroLateBatch.LATE] = { DESTINATIONS = { 0x2106, 0x2206, 0x2306 }, PALETTE = 0xE000 }, [E.TitleIntroLateBatch.SCROLL] = { DESTINATIONS = { 0x2106, 0x2186, 0x2206, 0x2286, 0x2306 }, PALETTE = 0xA000 }, }, SCROLL = { END_X = -0x200, FILL_X = -0x190, CLEAR_X = -0x1B0, STEP = 2, FADE_MAX = 0x78, DIRTY_MOVE = 0x04, DIRTY_FADE = 0x08 }, WORD_MODULUS = 0x10000, PULSE = { PHASE_COUNT = 6, WINDOW_X = -0x1B8, X_ORIGIN = 0x01FC, Y = 0x00EF, FRAME_STEP = 6, PALETTE = 0x2000 }, LANDING = { LEAD_IN = 0x0225, INITIAL_X = 0x7C00, INITIAL_Y = 0xB700, Y_OFFSET = 0x28, SPECIAL_Y_MIN = 0x0110, SPECIAL_Y_MAX = 0x011F, PALETTE = 0x2000, PHASES = { { X = 0x00F1, Y = 0x0071, DELAY = 0x0024 }, { X = 0x006E, Y = 0x0000, DELAY = 0x005A }, { X = 0x0071, Y = 0x0071, DELAY = 0x0048 }, { X = 0x002A, Y = 0x0071, DELAY = 0x0012 }, { X = 0x0000, Y = 0x0038, DELAY = 0x0024 }, { X = 0x0063, Y = 0x0038, DELAY = 0x0012 }, { X = 0x0000, Y = 0x0000, DELAY = 0x0000 }, }, }, ENTITY_COLOR = { COUNT = 4, WORDS = 15, GREEN_MASK = 0x000E, BLUE_MASK = 0x00E0, RED_MASK = 0x0E00, GREEN_STEP = 0x0002, BLUE_STEP = 0x0020, RED_STEP = 0x0200 }, SERVICE_DIRTY = 0x02, }; E.TitleIntroStage = { TEXT = { DESTINATIONS = { 0x2186, 0x2286, 0x2386 }, PALETTE = 0x8000 }, PROJECTION = { RESET_X = 0, RESET_Y = 0, BASE_X = 0x00C2, BASE_Y = 0x013C, BASE_PALETTE = 0xC000, X = 0x0060, Y = 0x0123, X_STEP = 0x0040, Y_STEP = 0x0018, PALETTE = 0x6000 }, TIMED = { PHASE_COUNT = 3, START_ELAPSED = 0x003C, PALETTE = 0xE000, PHASES = { { X = 0x0128, Y = 0x0113, DELAY = 6 }, { X = 0x011F, Y = 0x0129, DELAY = 6 }, { X = 0x0113, Y = 0x0145, DELAY = 6 } } }, SERVICE = { MODE = 1, DIRTY = 0x02, FIRST_ELAPSED = 0x00B3, MASK = 0x000B, STEP_COUNT = 4 }, WORD_MODULUS = 0x10000 }; E.TitleIntroSweepKind = { TARGETED = 1, LINEAR_A = 2, LINEAR_B = 3 }; E.TitleIntroSweep = { START_X = 0x0200, STOP_X = 0x0040, Y_OFFSET = 0x0018, PALETTE = 0x6000, WORD_MODULUS = 0x10000, TARGETED = { STEP = 9, PHASES = { { Y = 0x00BB, DELAY = 0x002A, TARGET_X = 0x0040 }, { Y = 0x00A3, DELAY = 0x0030, TARGET_X = 0x0040 }, { Y = 0x0113, DELAY = 0x004E, TARGET_X = 0x0145 }, { Y = 0x00E3, DELAY = 0x0030, TARGET_X = 0x0183 }, { Y = 0x00F8, DELAY = 0x006A, TARGET_X = 0x0040 }, { Y = 0x0105, DELAY = 0x002A, TARGET_X = 0x0104 }, { Y = 0x00BC, DELAY = 0x003C, TARGET_X = 0x0040 } } }, LINEAR_A = { STEP = 8, PHASES = { { Y = 0x00AC, DELAY = 0x0030 }, { Y = 0x00E6, DELAY = 0x003C }, { Y = 0x00BB, DELAY = 0x0030 }, { Y = 0x0116, DELAY = 0x003C }, { Y = 0x00B1, DELAY = 0x0030 }, { Y = 0x012A, DELAY = 0x003C }, { Y = 0x00AC, DELAY = 0x0030 }, { Y = 0x0116, DELAY = 0x003C } } }, LINEAR_B = { STEP = 0x000B, PHASES = { { Y = 0x0120, DELAY = 0x0036 }, { Y = 0x00D7, DELAY = 0x0048 }, { Y = 0x0094, DELAY = 0x0036 }, { Y = 0x00A6, DELAY = 0x0048 }, { Y = 0x010C, DELAY = 0x0036 }, { Y = 0x00E2, DELAY = 0x0048 }, { Y = 0x00C4, DELAY = 0x0036 }, { Y = 0x00F8, DELAY = 0x0048 } } } }; -- [C] 0x5ADD0/0x5AE9E records and 0x5AF62 scheduling. [C] 0x5A61A..0x5A888 sweep phase rows, deadlines, and leftward movement.; [C] 0x5A9E2..0x5B2E2 late intro text, scroll, landing and entity-color behavior; [C] 0x5AA5A..0x5AC70 tri-vid stage records and cadence.
E.TitleIntroPersistentAction = { PLAY_AUDIO = 1, STAGE_TRANSITION = 2, REPEATED_STAGE = 3, SET_ANCHOR = 4, FINAL_OVERLAY = 5 }; E.TitleIntroPersistentOutcome = { NO_OP = 0, PHASE = 1, TRANSITION = 2, REPEATED = 3, FINAL = 4 }; E.TitleIntroPersistent = { PHASES = { { SPRITE = 1, DELAY = 60 }, { SPRITE = 2, DELAY = 36 }, { SPRITE = 1, DELAY = 60 }, { SPRITE = 2, DELAY = 24 } }, COMPLETION_STAGE = 12, TRANSITION_STAGE = 4, ANCHOR_STAGE = 9, STAGE_DELAY = 9, WORD_MODULUS = 0x10000, TRANSITION_AUDIO = 0x2F, TRANSITION_COLOR_LINE = 1, TRANSITION_COLOR = 0x0EEE, ANCHOR_X = 0x0182, ANCHOR_Y = 0x00E2, FINAL_DESTINATION = 0x03B8, FINAL_COLUMNS = 9, FINAL_ROWS = 8, SPRITE_X = 0x0178, SPRITE_Y = 0x00D1, SPRITE_PALETTE_FLAGS = 0x2000 } -- [C] 0x5A244 resets and 0x5A252 advances this sequence.
E.TitleIntroTimedSprite = { DESCRIPTOR_COUNT = 6, FRAME_INTERVAL = 8, NO_DRAW = 0, DRAW = 1 }; E.TitleIntroFinalProjection = { DESCRIPTOR_COUNT = 3, FIRST_FRAME_WAIT = 6, FIRST_DELAY = 3, SECOND_DELAY = 6, THIRD_DELAY = 9, START_X = 0x0193, X_STEP = 4, Y = 0x013C, PALETTE_FLAGS = 0x6000, NO_DRAW = 0, DRAW = 1, TEXT_ASSET = { LANDING = 16, FLAG_CAB = 17, LAST_CREDSTICK = 18, TRANSACTION = 19, MOTEL = 20, REDMOND = 21 }, TEXT_DESTINATION = { LANDING = 0x2906, FLAG_CAB = 0x2986, LAST_CREDSTICK = 0x2A06, TRANSACTION = 0x2A86, MOTEL = 0x2B86, REDMOND = 0x2C06 } }; E.TitleIntroSequenceAction = { NONE = 0, RENDER_SPRITE = 1, PLAY_AUDIO = 2, STAGE_TRANSITION = 3, REPEATED_STAGE = 4, SET_ANCHOR = 5, FINAL_OVERLAY = 6 }; E.TitleIntroSequence = { PHASE_COUNT = 4, COMPLETION_STAGE = 12, ANCHOR_STAGE = 9, WORD_MODULUS = 0x10000, SPRITE_DESTINATION = 0x0826, SPRITE_COLUMNS = 12, SPRITE_ROWS = 11, SPRITE_PALETTE_FLAGS = 0, SPRITE_ROW_DELTA = 0, SPRITE_STREAM_STRIDE = 13, TRANSITION_AUDIO = 70, TRANSITION_START_COLOR = 0, TRANSITION_COLOR = 0x0EEE, ANCHOR_X = 0x013D, ANCHOR_Y = 0x0139, IDLE = { DELAY = 0, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.NONE, SECOND = E.TitleIntroSequenceAction.NONE }, STAGES = { { DELAY = 12, SPRITE = 1, FIRST = E.TitleIntroSequenceAction.RENDER_SPRITE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 24, SPRITE = 2, FIRST = E.TitleIntroSequenceAction.RENDER_SPRITE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 60, SPRITE = 3, FIRST = E.TitleIntroSequenceAction.RENDER_SPRITE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 12, SPRITE = 4, FIRST = E.TitleIntroSequenceAction.RENDER_SPRITE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.PLAY_AUDIO, SECOND = E.TitleIntroSequenceAction.STAGE_TRANSITION }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.SET_ANCHOR }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.NONE }, { DELAY = 9, SPRITE = 0, FIRST = E.TitleIntroSequenceAction.REPEATED_STAGE, SECOND = E.TitleIntroSequenceAction.FINAL_OVERLAY } } }; E.TitleIntroOverlayAction = { NONE = 0, PHASE = 1, FINAL = 2 }; E.TitleIntroOverlay = { PHASES = { { SPRITE = 1, DELAY = 12 }, { SPRITE = 2, DELAY = 12 }, { SPRITE = 3, DELAY = 12 }, { SPRITE = 4, DELAY = 24 }, { SPRITE = 5, DELAY = 24 }, { SPRITE = 6, DELAY = 12 } }, WORD_MODULUS = 0x10000, FINAL_ELAPSED = 0x0168, SCROLL_START = 0x0120, SCROLL_INCREMENT = 0x00AA, SCROLL_DIRTY_BIT = 0x04, PHASE_DESTINATION = 0x0600, PHASE_COLUMNS = 0x0010, PHASE_ROWS = 0x000F, PHASE_FLAGS = 0x4000, PHASE_ROW_DELTA = 0, PHASE_STREAM_STRIDE = 0x0011, FINAL_DESTINATION = 0x0786, FINAL_COLUMNS = 0x0013, FINAL_ROWS = 0x000C, FINAL_FLAGS = 0x4000, FINAL_ROW_DELTA = 0, FINAL_STREAM_STRIDE = 0x0014, FINAL_AUDIO = 0x2E }; E.TitleIntroMotion = { PHASES = { { DELAY = 0x003C, POSITION = 0x0001, STEP = 0x0000 }, { DELAY = 0x0006, POSITION = 0x011A, STEP = 0x0004 }, { DELAY = 0x000C, POSITION = 0x0000, STEP = 0x0006 }, { DELAY = 0x0012, POSITION = 0x0000, STEP = 0x0008 }, { DELAY = 0x003C, POSITION = 0x0001, STEP = 0x0000 } }, WORD_MODULUS = 0x10000, FINISH_ELAPSED = 0x0167, Y = 0x0133, PALETTE_FLAGS = 0x6000 }; E.TitleIntroMotionResult = { NO_OP = 0, SPRITE = 1, FINISHED = 2 }; E.TitleIntroDualSprite = { SPRITE_COUNT = 8, PHASE_COUNT = 4, WORD_MODULUS = 0x10000, FRAME_INTERVAL = 6, LEFT_X = 0x0183, LEFT_Y = 0x00BE, RIGHT_X = 0x01AB, RIGHT_Y = 0x00D7, PALETTE_FLAGS = 0x6000 }; E.TitleIntroDualSpriteControl = { RESET = 0, STOP = 1 }; -- [C] 0x5A0A4..0x5A1BE: phase records and sequence transitions; 0x5A1D2: delays; 0x59F7A..0x59FC6: six overlay intervals, horizontal pan, and terminal map stream; 0x5A3BE motion phases; 0x5A4B4/0x5A4C2 dual-sprite control and cadence.
-- Music sequence ids, same GEMS id space as E.SoundId; started through
-- play_music 0x530EA (stop same id, then start; gated by FFFC08) [C].
E.MusicId = {
    TITLE_THEME = 0x00,              -- title ThemeStart (srx title loop) [C]; doc 10: also reset 0x1C5E [H role]
    FIELD_01 = 0x01, FIELD_02 = 0x02, -- scene profile +0x40 (0x2900) [C]
    MATRIX = 0x03,                   -- 0x17656 / 0x1B1A4 [C sites, name H]
    DECK_MENU = 0x04,                -- 0x1B15A [C site, name H]
    NODE_MENU = 0x05,                -- 0x1AEF8 [C site, name H]
    FIELD_06 = 0x06, FIELD_07 = 0x07, FIELD_08 = 0x08, FIELD_09 = 0x09, FIELD_0A = 0x0A,
    FIELD_0B = 0x0B, FIELD_0C = 0x0C, FIELD_0D = 0x0D, FIELD_0E = 0x0E, FIELD_0F = 0x0F,
    INTRO_PAGE_1 = 0x10, INTRO_PAGE_2 = 0x11, INTRO_PAGE_3 = 0x12,         -- 0x59C76/96/BC [C]
    ENDING = 0x13,                   -- 0x5BB4E [C]
}
-- Scene-55 ending timeline predicates and loop bounds from ROM 0x5BAC4 and
-- 0x5BC70. Sound ids 0x35/0x2C and ending music 0x13 already live in the
-- existing SoundId/MusicId tables above.
E.TarislarTombEnding = {
    LOOP_ITERATION_COUNT = 1001, -- D7=0x3E8 DBRA at 0x5BB5A..0x5BB84 [C]
    SHAKE_FIRST_T = 0x64, -- 0x5BC70 random(0x20), compare against 4 [C]
    SHAKE_END_T_EXCLUSIVE = 0xAA,
    SHAKE_RANDOM_BOUND = 0x20,
    SHAKE_RANDOM_THRESHOLD = 4,
    CAMERA_SHAKE_OFFSET_SIGN = -1,
    SCROLL_FIRST_T = 0x136,
    SCROLL_END_T_EXCLUSIVE = 0x190,
    SCROLL_STOP_OFFSET = -0x90,
    SCROLL_STEP = -2, -- FFDD0A/FFDD0E [C]
    PLANE_B_CLEAR_T = 0x30C, -- 0x5BC70 calls clear_and_fill_plane_b 0x102A [C]
    CHOREOGRAPHY_T_1 = 0x190, -- 0x5C744 [C]
    CHOREOGRAPHY_T_2 = 0x26C, -- 0x5C842 [C]
    CHOREOGRAPHY_T_3_FIRST = 0x26D, -- 0x5C88C on even t [C]
    CHOREOGRAPHY_T_3_LAST = 0x2BB,
    CHOREOGRAPHY_ONE_EXTRA_WAITS = 6, -- 0x5C788/78E/7AC/7EE/816/83A [C]
    NAME_MAP_SOURCE = 0x1F6532, -- 38x19 words consumed by 0x5C8C6 [C]
    NAME_MAP_COLUMNS = 0x26, -- DBF D7=0x25 at 0x5C88C [C]
    NAME_MAP_ROWS = 0x13, -- DBF D1=0x12 at 0x5C8C6 [C]
    FIELD_SCREEN_WIDTH = 320,
    FIELD_SCREEN_HEIGHT = 224,
    SPRITE_SCATTER_END_T = 0x06E, -- 0x5BD6A switches lists at 0x5BE00 [C]
    SPRITE_SCATTER_END_T_EXCLUSIVE = 0x0C8, -- 0x5BD6A returns at +0x96 [C]
    SPRITE_DEBRIS_START_T = 0x06E, -- 0x5BD6A initializes FFF1AC/B0/B2 [C]
    SPRITE_CITY_START_T = 0x190, -- 0x5BEA2/0x5C02E [C]
    SPRITE_CITY_SHIFT_END_T = 0x1F4, -- 0x5BEA2 [C]
    SPRITE_FLASH_START_T = 0x0FA, -- 0x5BEA2 alternate branch [C]
    SPRITE_FLASH_END_T = 0x26C, -- 0x5BEA2 alternate branch [C]
    SPRITE_MAIN_END_T = 0x352, -- 0x5BEA2 [C]
    SPRITE_BACKGROUND_ALT_T = 0x2BC, -- 0x5BEA2 [C]
    SPRITE_MAIN_Y_START = 0x44C0, -- 0x5BE80 [C]
    SPRITE_CITY_Y_STEP = 0x0033, -- 0x5BEA2 [C]
    SPRITE_MAIN_X = 0x0188, -- 0x5BEA2 [C]
    SPRITE_MAIN_ATTRIBUTE = 0x4000, -- 0x5BEA2/0x5C02E [C]
    SPRITE_CITY_X = 0x01BF, -- 0x5C02E [C]
    SPRITE_CITY_Y_OFFSET = 0x004D, -- 0x5C02E [C]
    SPRITE_FIXED_POINT_SCALE = 0x0040, -- 0x5BD6A logical-coordinate shift [C]
    SPRITE_WORD_MODULUS = 0x10000, -- 68000 word arithmetic [C]
    SPRITE_ANIMATION_PERIOD = 10, -- 0x5C016 [C]
    SPRITE_ANIMATION_COUNT = 2, -- table 0x5C016 [C]
    SPRITE_SPARK_PERIOD = 5, -- 0x5C01E [C]
    SPRITE_SPARK_COUNT = 4, -- table 0x5C01E [C]
    SPRITE_SPARK_X = 0x014A, -- 0x5BEA2 [C]
    SPRITE_SPARK_X_STEP = 4, -- 0x5BEA2 [C]
    SPRITE_SPARK_Y_OFFSET = 4, -- 0x5BEA2 [C]
    SPRITE_FLASH_ATTRIBUTE = 0x2000, -- 0x5C336/0x5BD6A [C]
    SPRITE_FLASH_PERIOD = 8, -- 0x5C336 [C]
    SPRITE_SCATTER_RANDOM_BOUND = 0x28, -- 0x5BD6A calls 0x0D3A [C]
    SPRITE_SCATTER_RANDOM_LIMIT = 4, -- 0x5BD6A [C]
    SPRITE_SCATTER_X = 0x00F0, -- 0x5BD6A [C]
    SPRITE_SCATTER_Y = 0x0117, -- 0x5BD6A [C]
    SPRITE_DEBRIS_X_START = 0x40C0, -- 0x5BD6A at t=0x6E [C]
    SPRITE_DEBRIS_Y_START = 0x3C00, -- 0x5BD6A at t=0x6E [C]
    SPRITE_DEBRIS_SAMPLE_T = 0x0A0, -- ROM 0x5BD6A debris sample [C]
    SPRITE_DEBRIS_ANIMATION_STEPS = 5, -- table 0x5BE62 [C]
    SPRITE_DEBRIS_FIRST_DURATION = 0x1E, -- table 0x5BE62 [C]
    SPRITE_DEBRIS_SHORT_DURATION = 0x0A, -- table 0x5BE62 [C]
    SPRITE_DEBRIS_LAST_DURATION = 0x28, -- table 0x5BE62 [C]
    SPRITE_OBJECTS_END_T = 0x17C, -- 0x5C0A6 returns at/after this t [C]
    SPRITE_OBJECT_A_INITIAL_X = 0x24C0, -- 0x5C06C FFF1CE [C]
    SPRITE_OBJECT_A_INITIAL_Y = 0x37C0, -- 0x5C06C FFF1D0 [C]
    SPRITE_OBJECT_B_INITIAL_X = 0x24C0, -- 0x5C06C FFF1DA [C]
    SPRITE_OBJECT_B_INITIAL_Y = 0x37C0, -- 0x5C06C FFF1DC [C]
    SPRITE_OBJECT_MOTION_ZERO = 0x000, -- signed deltas in 0x5C1FA/0x5C1D0 [C]
    SPRITE_OBJECT_MOTION_33 = 0x033, -- signed deltas in 0x5C1FA/0x5C1D0 [C]
    SPRITE_OBJECT_MOTION_66 = 0x066, -- signed deltas in 0x5C1FA/0x5C1D0 [C]
    SPRITE_OBJECT_MOTION_80 = 0x080, -- signed deltas in 0x5C1FA/0x5C1D0 [C]
    SPRITE_OBJECT_MOTION_99 = 0x099, -- signed deltas in 0x5C1FA/0x5C1D0 [C]
    SPRITE_OBJECT_MOTION_CC = 0x0CC, -- signed deltas in 0x5C1FA/0x5C1D0 [C]
    SPRITE_OBJECT_A_ROW_0_DURATION = 0x0A0, -- 0x5C1FA row 0 [C]
    SPRITE_OBJECT_A_SHORT_DURATION = 0x00A, -- 0x5C1FA rows 1-5 [C]
    SPRITE_OBJECT_A_ROW_6_DURATION = 0x064, -- 0x5C1FA row 6 [C]
    SPRITE_OBJECT_A_ROW_7_DURATION = 0x046, -- 0x5C1FA row 7 [C]
    SPRITE_OBJECT_A_ROW_8_DURATION = 0x000, -- 0x5C1FA row 8 [C]
    SPRITE_OBJECT_B_ROW_0_DURATION = 0x0AA, -- 0x5C1D0 row 0 [C]
    SPRITE_OBJECT_B_ROW_1_DURATION = 0x014, -- 0x5C1D0 row 1 [C]
    SPRITE_OBJECT_B_SHORT_DURATION = 0x00A, -- 0x5C1D0 rows 2-3 [C]
    SPRITE_OBJECT_B_ROW_4_DURATION = 0x064, -- 0x5C1D0 row 4 [C]
    SPRITE_OBJECT_B_ROW_5_DURATION = 0x046, -- 0x5C1D0 row 5 [C]
    SPRITE_OBJECT_B_ROW_6_DURATION = 0x000, -- 0x5C1D0 row 6 [C]
    SPRITE_OBJECT_B_ROW_7_DURATION = 0x0A0, -- 0x5C1D0 row 7 [C]
    SPRITE_FLASH_INTERVAL = 8, -- 0x5C336 [C]
    SPRITE_FLASH_LIMIT = 6, -- 0x5C336 [C]
    SPRITE_FLASH_INITIAL_X = 0x0106, -- 0x5C2FE calls 0x5C31C [C]
    SPRITE_FLASH_INITIAL_Y = 0x010B, -- 0x5C2FE calls 0x5C31C [C]
}
E.TarislarTombEndingSpriteList = {
    SCATTER = 0x1EF988, -- ROM 0x1EF988 [C]
    DEBRIS = 0x1EFAAA, -- ROM 0x1EFAAA [C]
    MAIN = 0x1EFB5C, -- ROM 0x1EFB5C [C]
    MAIN_END = 0x1EFBCA, -- ROM 0x1EFBCA [C]
    CITY = 0x1EF936, -- ROM 0x1EF936 [C]
    ANIMATION_0 = 0x1EFB9E, -- table 0x5C016 [C]
    ANIMATION_1 = 0x1EFBB8, -- table 0x5C016 [C]
    SPARK_0 = 0x1EFBEC, -- table 0x5C01E [C]
    SPARK_1 = 0x1EFBFE, -- table 0x5C01E [C]
    SPARK_2 = 0x1EFC10, -- table 0x5C01E [C]
    SPARK_3 = 0x1EFC22, -- table 0x5C01E [C]
    FLASH_0 = 0x1EFCA8, -- table 0x5C39C [C]
    FLASH_1 = 0x1EFCB2, -- table 0x5C39C [C]
    FLASH_2 = 0x1EFCCC, -- table 0x5C39C [C]
    FLASH_3 = 0x1EFD0E, -- table 0x5C39C [C]
    FLASH_4 = 0x1EFD48, -- table 0x5C39C [C]
    FLASH_5 = 0x1EFD6A, -- table 0x5C39C [C]
    OBJECT_A = 0x1EFC66, -- ROM list emitted by 0x5C0A6 [C]
    OBJECT_B = 0x1EFC34, -- ROM list emitted by 0x5C0A6 [C]
}
E.TarislarTombEndingRomEvent = {
    SPARSE_FLASH_SPAWN = 0x5C230, -- calls 0x5C31C only at listed t values [C]
    ENTITY_UPDATE = 0x5BD2C, -- per-frame entity service [C]
    CHOREOGRAPHY_ONE = 0x5C744, -- t=0x190 [C]
    CHOREOGRAPHY_TWO = 0x5C842, -- t=0x26C [C]
    CHOREOGRAPHY_THREE = 0x5C88C, -- even t=0x26D..0x2BB [C]
}
E.TarislarTombEndingEventKind = {
    SOUND = 1, -- host event tag [C]
    MUSIC = 2, -- host event tag [C]
    CAMERA_SHAKE = 3, -- host event tag [C]
    CAMERA_SCROLL = 4, -- host event tag [C]
    CLEAR_PLANE_B = 5, -- 0x102A at t=0x30C [C]
    ROM_EVENT = 6, -- host event tag [C]
    EXTRA_WAITS = 7, -- 0x5C744 advances FFDF88 six times [C]
    FLASH_SPAWN = 8, -- FFF14E/150/152/154 writes at 0x5C31C [C]
    PALETTE_LINE_0 = 9, -- 0x5CA74 to FFD880 [C]
    NAME_MAP_COLUMN = 10, -- one 19-word column from 0x1F6532 [C]
    NAME_MAP_BEGIN = 11, -- FFF1E2/FFF1E6 initialization at 0x5C842 [C]
    CLEAR_PLANES = 12, -- 0x0FFE and 0x102A in 0x5C744 [C]
    ZERO_SCROLL_WORDS = 13, -- FFDD08/C/0A/0E in 0x5C744 [C]
    PALETTE_LINE_3 = 14, -- 0x5C9B4 to FFD8E0 [C]
    BACKGROUND_CITY = 15, -- predecoded 0x1530/0x1728 output at t=0x190 [C]
    LOGO_REVEAL_OVERLAY = 16, -- predecoded 0x1F310E plus 0x1F6532 map [C]
}
-- GEMS command ops sent as FF op args (0x52E96) [C]; the host mixer logs the same ops.
E.AudioOp = { START = 0x10, STOP = 0x12, STOP_ALL = 0x16, ATTENUATE = 0x20 }
E.AudioTuning = {
    FADE_STEP = 0x14, FADE_STEPS = 6, FADE_STEP_FRAMES = 3,   -- 0x53126; 0xC24 waits d5+1 = 3 VBlanks [C]
    START_MENU_DUCK = 8,                                      -- 0xB62 -> 0x5315E(8) [C]; level meaning [H]
}
E.SceneId = { ALARM_COMBAT = 0x14, FINAL = 0x37 }                                    -- 0x1E04A, 0xA38 [C]
E.EventFn = { GUARD_SPOTS_YOU = 0x20FEC }                                            -- scheduled via 0x1E2E0 [C]

E.AiTuning = {   -- [C] unless marked
    THINK_FRAMES = 0x14, THINK_RETRY = -1, -- 0x13904 + FFE175 retry remains negative [C]
    ARRIVE_DIST = 0x1E0, FLANK_RADIUS = 0xE0, FLANK_ANGLE_DEGREES = 135,
    CLOSE_STRIKE_RANGE = 0x200, -- 0x15C58 accepts an actor target below this distance [C]
    PATROL_WAYPOINT_STRIDE = 0x4, -- 0x142F4 advances +0xE4 by one XY pair [C]
    FOLLOW_RADIUS_INITIAL = 0x20, -- 0x14512 first writes this radius [C]
    FOLLOW_RADIUS = 0xE0, -- 0x14516 overwrites the prior radius [C]
    FOLLOW_ANGLE_STEP_DEGREES = 135, -- 0x14532 / 0x1452A [C]
    FOLLOW_COLLISION_CLEAR_MAX = 0, -- 0x1455A/0x14580 accept nonpositive results [C]
    HELL_HOUND_CLOSE_RANGE = 0x0300, -- 0x14D04 close range action branch [C]
    HELL_HOUND_PURSUIT_RANGE = 0x0600, -- 0x14D04 pursuit branch ends at 0x0600 [C]
    PATROL_INITIAL_CURSOR = 0, -- 0x142FE clears +0xE4 at the list terminator [C]
    WORD_MAX = 0xFFFF, -- 0x1450E coordinate inputs are 16-bit words [C]
    FLEE_OFFSET = 0x2580, FLEE_CAMERA_BIAS = 0xA00, ENGAGE_DIST = 0x500, WATCH_DIST = 0x640,
    THON_ACTION_INTERVAL = 8, -- ROM 0x13A66 reloads after the shared action cooldown expires [C]
    HURT_BELOW = 4, CAST_MIN_STUN = 5, SPELL_GATE_MAX = 2, APPROACH_TICKS = 6,
    QUARTER_TURN_DEGREES = 90, NO_TARGET = 0x12345678, STEER_NONE = 0x1000, ALARM_FRAMES = 0x960,
    RELOAD_ROUNDS = 0x26, PATH_TRIES = 5, ANIM_TIMER_MASK = 0x7FF,
    TARGET_LIST_PHASE_MASK = 0x3F, -- raw 0x3F: FFDF88 mask at 0x13874 [C]
    WORLD_TARGET_LIST_PHASE = 0x0B, -- raw 0x0B: rebuild 0x1438C at 0x13874 [C]
    RUNNER_TARGET_LIST_PHASE = 0x0F, -- raw 0x0F: rebuild 0x14446 at 0x13874 [C]
}
-- Frozen pre-split reference only. Active Lua movement receives named host outcomes.
E.Collision = { BLOCKED = 0x7F, LOW_BITS = 0x1F, IMPASSABLE_FROM = 0x18 }
E.EntryDelayMax = { STATIC = 15, DYNAMIC_ENCOUNTER = 0x28 }                   -- repo heartbeat guard [H names]
E.Grid = {
    COLUMNS = 64,
    CELL_SIZE = 512,
    CELL_CENTER_OFFSET = 256,
} -- map grid derived from FF1700 [C]
E.FieldBarrier = {
    DIRECTIONS = {
        "north", "northeast", "east", "southeast",
        "south", "southwest", "west", "northwest",
    },
    -- World-space placement offsets recovered from 0x4AAC [C]. The values are
    -- expressed in map units; source heading words and action bytes stay at
    -- the native adapter boundary.
    CENTER_OFFSET_BY_DIRECTION = {
        north = { x = 0, y = -1152 },
        northeast = { x = 814, y = -814 },
        east = { x = 1152, y = 0 },
        southeast = { x = 814, y = 814 },
        south = { x = 0, y = 1152 },
        southwest = { x = -814, y = 814 },
        west = { x = -1152, y = 0 },
        northwest = { x = -814, y = -814 },
    },
    -- Relative grid cells form the wall shape. These offsets are named by
    -- compass direction instead of flattened row-major memory positions [C:
    -- 0x4BB0..0x4C02].
    FOOTPRINT_BY_DIRECTION = {
        north = {
            { x = 0, y = 0 }, { x = 1, y = 0 }, { x = -1, y = 0 },
            { x = 2, y = 0 }, { x = -2, y = 0 },
        },
        northeast = {
            { x = 0, y = 0 }, { x = -1, y = 0 }, { x = -2, y = 0 },
            { x = 0, y = 1 }, { x = 0, y = 2 },
        },
        east = {
            { x = 0, y = 0 }, { x = 0, y = -1 }, { x = 0, y = 1 },
            { x = 0, y = -2 }, { x = 0, y = 2 },
        },
        southeast = {
            { x = 0, y = 0 }, { x = -1, y = 0 }, { x = -2, y = 0 },
            { x = 0, y = -1 }, { x = 0, y = -2 },
        },
        south = {
            { x = 0, y = 0 }, { x = 1, y = 0 }, { x = -1, y = 0 },
            { x = 2, y = 0 }, { x = -2, y = 0 },
        },
        southwest = {
            { x = 0, y = 0 }, { x = 1, y = 0 }, { x = 2, y = 0 },
            { x = 0, y = -1 }, { x = 0, y = -2 },
        },
        west = {
            { x = 0, y = 0 }, { x = 0, y = -1 }, { x = 0, y = 1 },
            { x = 0, y = -2 }, { x = 0, y = 2 },
        },
        northwest = {
            { x = 0, y = 0 }, { x = 1, y = 0 }, { x = 2, y = 0 },
            { x = 0, y = 1 }, { x = 0, y = 2 },
        },
    },
    SPRITE_FRAME_COUNT = 4,
    SPRITE_VARIANT_COUNT = 5,
    SPRITE_SEGMENT_COUNT = 2,
    SPRITE_PIXEL_OFFSETS_BY_DIRECTION = {
        north = {
            { x = 0, y = 0 }, { x = 32, y = 0 }, { x = -32, y = 0 },
            { x = 64, y = 0 }, { x = -64, y = 0 },
        },
        northeast = {
            { x = 0, y = 0 }, { x = -32, y = 0 }, { x = -64, y = 0 },
            { x = 0, y = 32 }, { x = 0, y = 64 },
        },
        east = {
            { x = 0, y = 0 }, { x = 0, y = -32 }, { x = 0, y = 32 },
            { x = 0, y = -64 }, { x = 0, y = 64 },
        },
        southeast = {
            { x = 0, y = 0 }, { x = -32, y = 0 }, { x = -64, y = 0 },
            { x = 0, y = -32 }, { x = 0, y = -64 },
        },
        south = {
            { x = 0, y = 0 }, { x = 32, y = 0 }, { x = -32, y = 0 },
            { x = 64, y = 0 }, { x = -64, y = 0 },
        },
        southwest = {
            { x = 0, y = 0 }, { x = 32, y = 0 }, { x = 64, y = 0 },
            { x = 0, y = -32 }, { x = 0, y = -64 },
        },
        west = {
            { x = 0, y = 0 }, { x = 0, y = -32 }, { x = 0, y = 32 },
            { x = 0, y = -64 }, { x = 0, y = 64 },
        },
        northwest = {
            { x = 0, y = 0 }, { x = 32, y = 0 }, { x = 64, y = 0 },
            { x = 0, y = 32 }, { x = 0, y = 64 },
        },
    },
}
E.Heading = { UP = 0x0000, RIGHT = 0x4000, DOWN = 0x8000, LEFT = 0xC000 }      -- +0x2E/+0x34 words (emulator run5) [C]
E.Direction = { UP = 0, RIGHT = 2, DOWN = 4, LEFT = 6 }                                -- 0x148CA index [C]
E.DirectionStep = { [0] = -0x40, [2] = 1, [4] = 0x40, [6] = -1 }                      -- 0x148CA values [C]

-- ===== Menus (refactor/menu, docs/09) =====
-- FFDD22 event word from 0x195C: high byte = new edges, low byte = held [C]
E.Pad = { UP = 0x0100, DOWN = 0x0200, LEFT = 0x0400, RIGHT = 0x0800, B = 0x1000, C = 0x2000, A = 0x4000, START = 0x8000,
          HELD_UP = 0x0001, HELD_DOWN = 0x0002, HELD_LEFT = 0x0004, HELD_RIGHT = 0x0008,
          EDGES = 0xFF00, DPAD = 0x0F00 }
E.MenuSound = { MOVE = 0x25, SELECT = 0x24, JACK_IN = 0x1A, DAMAGE = 0x18 }   -- 0x1A: 0xE47A jack-in [C]   -- 0x10E2E / 0x10E4E / 0x11A72 via 0x530DE [C]
E.MatrixDeckMode = { ATTACK = 0xFF, BALANCED = 0x00, DEFENSE = 0x01 }      -- FFF0B7: A/B/C split the Matrix pool [C]
E.MatrixProgramStatus = {
    LOADING = 0, READY = 1, SCANNING = 2, ATTACKING = 3, MASKING = 4,
    RUNNING = 5, SUCCESS = 6, FAILURE = 7, EVADED = 8, HIT = 9,
    RESISTED = 10, NOT_IN_COMBAT = 11, SYNTAX_ERROR = 12, NO_ALERT = 13,
    PASSIVE_ALERT = 14, ACTIVE_ALERT = 15,
} -- FFF0E8 label selector; status 3 is “Attacking...” [C 0x1B734]
E.MatrixAlertState = { NONE = -1, PASSIVE = 0, ACTIVE = 1 }
E.MatrixCodeParity = { EVEN = 0, ODD = 1 }
E.MatrixProgramFailure = { ALERT_IC_CODE_THRESHOLD = 0x11, UNLOAD_FRAME = 78, FINISH_FRAME = 156 } -- [C] transition phases 6/12 from ROM 0x1B282.
E.MatrixProgramId = { ATTACK = 0, SLOW = 1, DEGRADE = 2, REBOUND = 3, MEDIC = 4, SHIELD = 5, SMOKE = 6, MIRRORS = 7, SLEAZE = 8, DECEPTION = 9, RELOCATE = 10, ANALYZE = 11 }
E.MatrixPersonaAsset = { ATTACK_STEP_1 = 0, ATTACK_STEP_2 = 1, ATTACK_STEP_3 = 2, SLOW_STEP_1 = 3, SLOW_STEP_2 = 4, SLOW_STEP_3 = 5,
    BOTH_ARMS_INITIAL = 6, BOTH_ARMS_RAISED = 7, MEDIC_GLOW_1 = 8, MEDIC_GLOW_2 = 9, MEDIC_GLOW_3 = 10, MEDIC_GLOW_4 = 11, MEDIC_GLOW_5 = 12,
    DIVE_1 = 13, DIVE_2 = 14, DIVE_3 = 15, DIVE_4 = 16, DIVE_5 = 17, FLY = 18, COMBAT_BACK = 19, HIT_RECOIL = 20, SLOW_THROW_FIRST = 21, FLY_WIDE = 96, DAMAGED_IDLE = 97, DUMP_STATIC_OVERLAY = 98 }
E.MatrixProgramTiming = {
    INACTIVE_FRAME = -1,
    RESULT_FRAMES = 63,
} -- 0x19976 result update after 0x0BD2 waits [C]
E.MatrixProgramAnimation = {
    NO_BEAM = -1,
    ATTACK_BEAM_RETURN = 1,
    PROJECTILE_START_FRAME = 17,
    MISS_TRACK_FIRST = 0,
    MISS_TRACK_SECOND = 1,
    MISS_TRACK_COUNT = 2,
}
E.MatrixProgramRefresh = {
    NONE = -1, FIRST_STAGE_FRAMES = 3, READY_STAGE = 12, READY_DELAY_FRAMES = 2,
} -- FFF0E4 refresh counter: first update at 0x17EEE; stop at 12 [C]
E.MatrixIcAlertBonus = {
    NONE = 0, PASSIVE = 1, ACTIVE = 2,
} -- 0x17E78 interval bonus by FFF0A0 alert [C]
E.MatrixIcSchedulerValue = {
    BASE_INTERVAL_UNITS = 0x1B,
    FRAMES_PER_INTERVAL_UNIT = 20,
    ACTIVE_ACTION_FRAMES = 77,
} -- 0x1B and x20 from 0x17E78 [C]
E.MatrixIcPhaseFrames = { IC_FLASH = 30, PROJECTILE = 30, DAMAGE = 8, MISS_RETURN = 16, HIT_POSE = 16, MISS_DODGE_TAIL = 2, REFLECT = 30 } -- FFE076 phase durations: 0x56324 / 0x563CC and GPGX Rebound phase 6 [C]
-- 0x549F6 writes the node-menu ALERT footer colour (CRAM word at FFD8FC)
-- from FFF0A0: negative = no alert, zero = passive, positive = active [C].
E.MatrixAlertFooterColor = {
    NO_ALERT = 0x00C0,      -- 0x54A0A: green
    PASSIVE_ALERT = 0x00CC, -- 0x54A12: yellow
    ACTIVE_ALERT = 0x000C,  -- 0x54A1A: red
}
E.MatrixIcDumpPhase = { NONE = 0, STATIC_NOISE = 1, STATIC_HOLD = 2, BLACK = 3 }
E.MatrixIcDumpFrames = { STATIC_NOISE = 60, STATIC_HOLD = 12, BLACK = 54 }
-- ROM 0x1AF3E starts the dump on impact; 0x1B302 clears it at 60; logout is 54 frames.
E.MatrixIcActionPhase = { IDLE = 0, IC_FLASH = 1, PROJECTILE = 2, DAMAGE = 3, MISS_RETURN = 4, HIT_POSE = 5 }; E.MatrixPlaneATileEffectFrame = { NONE = -1, SPARK_1 = 0, SPARK_2 = 1 } -- FFE076 action phases: 0 idle, 1..5 active (0x1A396 gate) [C]
-- The node's IC-combo byte indexes two selector bytes at ROM 0xE31A7.
E.MatrixIcComboId = {
    COMBO_00 = 0x00, COMBO_01 = 0x01, COMBO_02 = 0x02, COMBO_03 = 0x03,
    COMBO_04 = 0x04, COMBO_05 = 0x05, COMBO_06 = 0x06, COMBO_07 = 0x07,
    COMBO_08 = 0x08, COMBO_09 = 0x09, COMBO_0A = 0x0A, COMBO_0B = 0x0B,
    COMBO_0C = 0x0C, COMBO_0D = 0x0D, COMBO_0E = 0x0E, COMBO_0F = 0x0F,
    COMBO_10 = 0x10, COMBO_11 = 0x11, COMBO_12 = 0x12, COMBO_13 = 0x13,
    COMBO_14 = 0x14, COMBO_15 = 0x15, COMBO_16 = 0x16, COMBO_17 = 0x17,
    COMBO_18 = 0x18, COMBO_19 = 0x19, COMBO_1A = 0x1A,
} -- [C] raw selector indices, ROM 0xE31A7..0xE31DC
E.MatrixWorldEffectMode = { MODE_00 = 0x00, MODE_01 = 0x01, MODE_02 = 0x02, MODE_03 = 0x03, MODE_04 = 0x04, MODE_05 = 0x05, MODE_06 = 0x06, MODE_07 = 0x07, MODE_08 = 0x08, CRASH = 9, NO_MODE = 0xFF } -- [C] selector values at ROM 0xE31A7; records at 0x1A9CE
E.MatrixWorldModelId = { MODEL_00 = 0x00, MODEL_01 = 0x01, MODEL_02 = 0x02, MODEL_03 = 0x03, MODEL_04 = 0x04, MODEL_05 = 0x05 }; E.MatrixNodePaletteTheme = { BLUE = 1, GREEN_4 = 2 } -- [C] model IDs index world-model records at ROM 0xE2EDA; Green-4 palette from the System 1/node 0 ROM capture.
-- Signed view used by ROM branches after FFF0B7 is loaded into a signed word.
E.MatrixModeResult = { ATTACK = -1, BALANCED = 0, DEFENSE = 1 }; E.MatrixNodeKnowledge = { UNKNOWN = 0, FULL = 4 }; E.MatrixProgramEffectAsset = { DEFENSE_SHURIKEN_LARGE = 9, DEFENSE_SHURIKEN_MEDIUM = 10, DEFENSE_SHURIKEN_SLIM = 11, DEFENSE_SHURIKEN_SMALL = 12, BALANCED_PROJECTILE_LARGE = 13, BALANCED_PROJECTILE_MEDIUM = 14, BALANCED_PROJECTILE_ANGLED = 15, BALANCED_PROJECTILE_SMALL = 16, BALANCED_PROJECTILE_TINY = 17, BALANCED_PROJECTILE_TIP = 18, BALANCED_PROJECTILE_TURN = 19, BALANCED_PROJECTILE_FORM_TWO = 20, BALANCED_PROJECTILE_FORM_THREE = 21 }
E.MatrixPersonaCondition = { DEFEATED = 0 }
E.MatrixPersonaPose = { FLY = 0, COMBAT_BACK = 1, DIVE = 2, ATTACK_STEP_1 = 3, ATTACK_STEP_2 = 4, ATTACK_STEP_3 = 5, SLOW_THROW = 6, BOTH_ARMS = 7, HIT_RECOIL = 8, DAMAGED_IDLE = 9 }; E.MatrixNodeFlash = { NONE = 0, WHITE = 255 }
E.MatrixIcExitPhase = { NONE = 0, EXPLOSION = 1, DIVE = 2, WIPE = 3, MENU = 4 }
E.MatrixIcAttackSprite = { SMALL = 7, LARGE = 8, CHARGE = 22, PROJECTILE_LARGE = 23 }
E.MatrixPersonaPose.DODGE = 10
E.MatrixPersonaAsset.MISS_DODGE = 99
-- Native Matrix run lifecycle translated from the source run word and its
-- completion gate into explicit gameplay state.
E.MatrixRunStatus = {
    PENDING = "pending",
    INACTIVE = "inactive",
    ACTIVE = "active",
    COMPLETED = "completed",
}
E.MatrixRunAction = {
    DELETE_FILE = "delete_file",
    UPLOAD_FILE = "upload_file",
    CRASH_SYSTEM = "crash_system",
    DOWNLOAD_FILE = "download_file",
}
-- Stable Matrix UI message identities. ROM text pointers are import provenance,
-- never gameplay results or runtime lookup keys.
E.MatrixMessageId = {
    ACTION_FAILED = "matrix.action_failed",
    ALERT_CANCELLED = "matrix.alert_cancelled",
    NO_ALERTS = "matrix.no_alerts",
    SHUTDOWN = "matrix.shutdown",
    OFFLINE = "matrix.offline",
    ERASE_OBJECTIVE = "matrix.erase_objective",
    ERASED = "matrix.erased",
    LOCKOUT = "matrix.lockout",
    SEARCHING = "matrix.searching",
    NOTHING = "matrix.nothing",
    OBJECTIVE_FOUND = "matrix.objective_found",
    UPLOAD_DONE = "matrix.upload_done",
    STORED_OBJECTIVE = "matrix.stored_objective",
    STORED = "matrix.stored",
    SEARCH_DOT = "matrix.search_dot",
    STORY_FILE = "matrix.story_file",
    FILE_METER = "matrix.file_meter",
    DOWNLOAD_FILE = "matrix.download_file",
    DOWNLOAD_CANCELLED = "matrix.download_cancelled",
    FIVE_FILES = "matrix.five_files",
    NO_STORAGE = "matrix.no_storage",
    STORAGE_SUFFIX = "matrix.storage_suffix",
    SYSTEM_ALERT = "matrix.system_alert",
    SYSTEM_OVERLOAD = "matrix.system_overload",
}
-- Stable gameplay identities for the Johnsons that offer work. Native import
-- code maps source scene/context values to these IDs before Lua sees them.
E.RunId = {
    GHOUL_BOUNTY = "ghoul_bounty",
    BODYGUARD_ESCORT = "bodyguard_escort",
    PACKAGE_DELIVERY = "package_delivery",
    GANG_CONTRACT = "gang_contract",
    PACKAGE_RECOVERY = "package_recovery",
    EMPLOYEE_RECRUITMENT = "employee_recruitment",
    MATRIX_OBJECTIVE = "matrix_objective",
}
E.RunContact = {
    JUMP_HOUSE = "jump_house",
    MATCHSTICK = "matchstick",
    BIG_RHINO = "big_rhino",
    WANDERER = "wanderer",
    ICARUS_DESCENDING = "icarus_descending",
}
E.PartyWipeDestination = {
    LITTLE_CHIBA = 0, -- 0xC7EC -> 0x2A44, scene 2 [C]
    DOCWAGON = 1, -- 0xC7E0 -> 0x2A32, scene 0 [C]
    NONE = 0xFF, -- no pending wake destination [H host sentinel]
}
E.PartyWipeRunnerRefresh = {
    FIRST_SLOT = 0, -- 0x397A wraps the active pointer to FF0100 [C]
    SLOT_COUNT = 3, -- 0x391A walks the three player records [C]
    TERMINAL_RECORD_TYPE = 2, -- 0x3964 wraps after the type-2 record [C]
}
-- 0x2AEA/0x2B24 arrival records, consumed by 0x2B78 and aligned with
-- ANDI.W #0xFF80 before the scene loader publishes FFFBF8 [C].
E.PartyWipeArrival = {
    [E.PartyWipeDestination.DOCWAGON] = {
        scene = 0, x = 0x6900, y = 0x3A80,
        -- 0x2AEA camera anchor is 0x6260/0x2D40; actor record 0 follows [C]
    },
    [E.PartyWipeDestination.LITTLE_CHIBA] = {
        scene = 2, x = 0x6F00, y = 0x2780,
        -- 0x2B24 camera anchor is 0x66F0/0x2310; actor record 0 follows [C]
    },
}
-- Lua menu state names the visible section. The numeric page selectors and
-- ROM handler addresses stay in the native boundary enum source used only to
-- generate the C++ adapter enum; gameplay scripts do not receive them.
E.CommandSection = {
    INVENTORY_LEFT = "inventory_left",
    INVENTORY_RIGHT = "inventory_right",
    CLIPS = "clips",
    ATTRIBUTES_SKILLS = "attributes_and_skills",
    CYBERWARE = "cyberware",
    MAGIC = "magic",
    POCKET_SECRETARY = "pocket_secretary",
}
E.InventoryGrid = { COLUMNS = 2, ROWS = 4, CURSOR_DX = 0x28, CURSOR_DY = 0x18 }   -- FFF0D1 clamp 0..3, 0x11592 mulu [C]
-- Screen ids for the Lua route stack (refactor names; the ROM has nested blocking loops instead) [C structure, names ours]
E.MenuScreen = { COMMAND = 1, POSTURE = 2, ITEM_ACTION = 3, CLIPS = 4, ATTRIBUTES_SKILLS = 5, CYBERWARE = 6, MAGIC = 7,
                 MAGICAL_DEFENSE = 8, POCKET_SECRETARY = 9, NOTEBOOK = 10, DISMISS_RUNNER = 11, FIRST_AID = 12,
                 AUTOMATIC_USE = 13, INVENTORY_TRADE = 14, DISCARD_CONFIRM = 15, SAVE_LOAD = 16, GROUP_ITEMS = 17,
                 CYBERDECK = 18, MESSAGE = 19, MR_JOHNSONS = 20, NOTEBOOK_TIPS = 21, CLIP_TRADE = 22,
                 RELOAD_CONFIRM = 23, UPGRADE_PROMPT = 24, MAGIC_FORCE = 25, MAGIC_POSTURE = 26,
                 DEBUG_MENU = 27, DEBUG_PICK_SYSTEM = 28, SAVE_SLOT = 29, PULL_PLUG = 30,
                 DECK_PROGRAM = 31, DECK_CYBERINFO = 32, DECK_STORAGE = 33, DECK_MAP = 34,
                 NOTEBOOK_CONTACTS = 35, NOTEBOOK_SHADOWRUNNERS = 36,
                 MATRIX_NODE_ACTION = 37, MATRIX_ENTRY = 38,
                 MATRIX_SEARCH = 39, TAXI_SELECTOR = 40,
                 NOTEBOOK_CURRENT_RUN = 41, SHOP = 42,
                 STARTUP_OPTIONS = 43, HOTEL_OPTIONS = 44, HOTEL_CHECKOUT = 45,
                 HOSPITAL_OPTIONS = 46, HOSPITAL_MEDICAL_ATTENTION = 47,
                 HOSPITAL_LEAVE_CONFIRMATION = 48,
                 DIALOGUE_BUTTON_CHOICES = 49, DIALOGUE_CURSOR_CHOICES = 50,
                 DIALOGUE_VID_PHONE_CONTACTS = 51,
                 DIALOGUE_HOSTED_CHOICES = 52,
                 POCKET_SECRETARY_OPTIONS = 53,
                 -- Port-only fallback page for a dialogue dead end (no ROM screen)
                 DIALOGUE_DEAD_END = 54 }
-- Presenter regions (docs/09 section 10.1 coordinates) [C positions]
E.MenuRegion = { ITEM_PICTURE = 0x0001, ITEM_HEADER = 0x0002, RATING = 0x0004, DAMAGE_POWER = 0x0008, COMBAT_BARS = 0x0010,
                 WEAPON_BARS = 0x0020, ARMOR = 0x0040, POSTURE_BLOCK = 0x0080, BUTTON_STRIP = 0x0100,
                 COMMAND_LABEL = 0x0200, INVENTORY_CURSOR = 0x0400, POSTURE_LABEL = 0x0800, SIDEBAR_SLOT = 0x1000,
                 MESSAGE = 0x2000, SUBMENU = 0x4000, FULL = 0x8000 }
E.MenuTransition = { NONE = 0, PUSH = 1, POP = 2, REPLACE = 3, REBUILD = 4, EXIT = 5 }
-- Shared declarative content for static field panels. ROM 0xFBA6 passes the
-- C89C0 text block and 0x106DA bar rows to the common VDP writer; the host
-- uses these typed roles to present the same content in a native panel.
E.MenuPanelBackground = { NONE = 0, COMMAND_CONTENT = 1 }
E.MenuPanelPosture = { VISIBLE = 1, HIDDEN = 2 }
E.MenuPanelElement = { TEXT = 1, BAR = 2 }
E.MenuPanelText = {
    MAGIC_DEFENSE_TITLE = 1,
    MAGIC_DEFENSE_RULE = 2,
    MAGIC_DEFENSE_PHYSICAL = 3,
    MAGIC_DEFENSE_MANA = 4,
}
-- The shared menu text writer selects focus line 0x4000 for the active
-- Attributes/Skills detail and its confirmation prompt [C 0xD9B8, 0xD53C].
E.MenuTextTone = { STANDARD = "standard", FOCUSED = "focused" }
-- Optional port preference for B. ROM mode leaves each source screen's B
-- branch untouched; ALWAYS_CANCEL is applied once by menu.route before the
-- active screen handler receives the edge.
E.MenuBPolicy = { ROM = "rom", ALWAYS_CANCEL = "always_cancel" }
E.MenuBPolicyCode = { ROM = 0, ALWAYS_CANCEL = 1 }
E.MenuInputAction = {
    IGNORE = 0, FORWARD = 1, UP = 2, DOWN = 3, CONFIRM = 4,
    BACK = 5, PAGE = 6, CANCEL = 7, BUTTON_A = 8, BUTTON_B = 9,
    BUTTON_C = 10, MENU_CANCEL = 11,
}
-- ROM 0x134D2 overlays the cab map from 0xD4298; 0x13726 writes its
-- destination caption on palette line 3. Longplay frame min_001/f_1650
-- shows the resulting white caption over a black strip.
E.TaxiCaptionPresentation = { WHITE_ON_BLACK = "white_on_black" }
E.FieldReturnTransitionPhase = {
    NONE = 0, MENU_FADE_OUT = 1, BLACK_HOLD = 2, FIELD_FADE_IN = 3, COMPLETE = 4,
}
E.FieldReturnTransitionTiming = {
    MENU_UNCHANGED_THROUGH = 2,
    FADE_OUT_FIRST_FRAME = 3,
    FADE_OUT_LAST_FRAME = 15,
    BLACK_HOLD_LAST_FRAME = 99,
    FADE_IN_FIRST_FRAME = 100,
    FIELD_LIVE_FRAME = 112,
    PALETTE_STEPS = 7,
}
E.DisplayBlank = { OFF = 0x8134, ON = 0x8174 }   -- VDP reg 1 writes around a build [C]
E.MenuMask = { LEAD = 1, REVEAL = 2 }   -- port host phases for staged partial frames (not ROM values)
E.WindowPlane = { SIDEBAR = 0x9191, OFF = 0x9100 } -- VDP reg 0x11 [C]

E.KarmaUpgrade = {
    AVAILABLE = "available", INVALID = "invalid",
    NOT_UPGRADEABLE = "not_upgradeable", UNKNOWN_RACE = "unknown_race",
    CLASS_RESTRICTED = "class_restricted", AT_LIMIT = "at_limit",
} -- semantic outcomes for the 0xD82A upgrade rules [C]
E.Skill = { SORCERY = 0, FIREARMS = 1, PISTOLS = 2, SMGS = 3, SHOTGUNS = 4, BIOTECH = 8 }   -- selection order in the Attributes/Skills grid [C]
E.RunnerRace = {
    HUMAN = "human", ELF = "elf", DWARF = "dwarf", ORC = "orc", TROLL = "troll",
} -- named profile race translated from +0x9A [C 0xC22A6]
E.RunnerClass = {
    MAGE = "mage", SHAMAN = "shaman", SAMURAI = "samurai", DECKER = "decker",
}
E.RunnerClass.CASTERS = {
    [E.RunnerClass.MAGE] = true, [E.RunnerClass.SHAMAN] = true,
} -- class-specific gameplay set; source caster gate is +0x9B < 2 at 0xFBA6 [C]
E.BuildingPurchaseResult = {
    PURCHASED = "purchased", -- 0x10D728 -> 0x10DC84: “The item you have requested is on its way.”; “May the Yakuza guide you, Joshua-san.” follows [C 0x24A4E/0x24A9E]
    INSUFFICIENT_FUNDS = "insufficient", -- 0x10D730 -> 0x10DCD6, “You cannot buy what you desire with something you do not have.” [C]
    INVENTORY_FULL = "inventory_full", -- 0x10D738 -> 0x10DD61, “I am so sorry, Joshua-san, but this transaction must wait.” [C]
    CLASS_RESTRICTED = "class_restricted", -- 0x110A22 -> 0x1109B1: “This little item isn't going to do you any good. Maybe one of your magically inclined chums could call me back.” [C 0x24A68]
    SERVICE_UNAVAILABLE = "service_unavailable",
}
E.BuildingPurchaseOffer = {
    HEAVY_COMBAT_ARMOR = {
        item_id = E.ItemId.HEAVY_COMBAT_ARMOR,
        phase = 0,
        price = 0x7530,
    }, -- 0xEB: choice 0x104234; no class gate; slot 0x22874 precedes 0x21A4E funds gate; full/poor/success -> 0x10D738/0x10D730/0x10D728; write item 0x32 and clear +8 at 0x24A4A/0x24A50; no flags [C 0x12D060/0x24A1E]
    POWER_FOCUS_PHASE_4 = {
        item_id = E.ItemId.POWER_FOCUS,
        phase = 4,
        price = 0x13880,
        eligible_classes = E.RunnerClass.CASTERS,
    }, -- 0xEC: offer 0x10DBAD names Power Focus/$80,000; BMI 0x24A62 after compare 0x24A5C admits class 0/1, other classes -> 0x110A22; slot 0x22874 precedes 0x21A4E funds; full/poor/success -> 0x10D738/0x10D730/0x10D728; write item 0x18/phase 4 at 0x24A9A/0x24AA0; no flags [C 0x12D064/0x24A56]
} -- Offer choice strings at 0x104234/0x104256; decline string at 0x105101 [C]
E.RunnerAttribute = {
    BODY = "body", QUICKNESS = "quickness", STRENGTH = "strength",
    CHARISMA = "charisma", INTELLIGENCE = "intelligence", WILLPOWER = "willpower",
} -- named runner profile values translated by the native record adapter [C 0xC1A2A]
E.RunnerSkill = {
    SORCERY = "sorcery", FIREARMS = "firearms", PISTOLS = "pistols",
    SMGS = "smgs", SHOTGUNS = "shotguns", MELEE_COMBAT = "melee_combat",
    THROWING = "throwing", COMPUTER = "computer", BIOTECH = "biotech",
    ELECTRONICS = "electronics", REPUTATION = "reputation",
    NEGOTIATION = "negotiation",
} -- named runner profile values translated by the native record adapter [C 0xC1A2A]
-- Semantic action names stay in Lua. Their source selector values belong to
-- tools/native_boundary_enums.lua, used only by native compatibility adapters.
E.InventoryAction = {
    EQUIP_OR_USE = "equip_or_use",
    DISCARD = "discard",
    TRADE = "trade",
    CANCEL = "cancel",
}
E.ItemBranch = {
    FIRST_AID = "first_aid",
    AUTOMATIC_USE = "automatic_use",
    WEAPON_OR_GEAR = "weapon_or_gear",
    ARMOR = "armor",
}
E.WeaponSelectionState = {
    EMPTY = "empty",
}
E.ClipsAction = {
    RELOAD = "reload",
    TRADE = "trade",
    DISTRIBUTE = "distribute",
    CANCEL = "cancel",
}
E.ClipTradeAction = {
    INCREASE = "increase",
    DECREASE = "decrease",
    TRADE = "trade_clips",
    CHANGE_RECIPIENT = "change_recipient",
}
E.DebugOption = {
    NUYEN = "nuyen",
    SPELLS = "spells",
    TEST_DECK = "test_deck",
    PICK_SYSTEM = "pick_system",
    HEAL_ALL = "heal_all",
    KARMA = "karma",
    CONTACTS = "contacts",
    WALK_FAST = "walk_fast",
}
E.SaveLoadOption = { SAVE = "save", LOAD = "load" } -- ROM 0xC2600 order [C]
E.PocketOption = {
    NOTEBOOK = "notebook",
    GROUP_ITEMS = "group_items",
    CYBERDECK = "cyberdeck",
    DISMISS_RUNNER = "dismiss_runner",
    SAVE_LOAD = "save_load",
    OPTIONS = "options",
    DEBUG = "debug",
}
-- FFFC2C state long: bits 0..12 unlock Vid-Phone contacts. 0xE506 loads the
-- full word and 0xF5F4 scans only indices 0..12 [C]; high bits remain active
-- state (scene-20 entry bit 26, Hollywood access bit 28) and must be preserved
-- when setting an individual contact. Names follow dialogue.lua
-- vid_phone_contacts (source_index).
E.VidPhoneContact = {
    CAPT_QUINTON_JAYMES = 0, ALESANDRO_HOBBS = 1, SHARKEY = 2, KIPP_DAVID = 3,
    WILMA_TEMMENHOFF = 4, MACKLEMANN = 5, GREGORY_WILNS = 6, MR_FARADOUCHI = 7,
    AGIRA_TETSUMI = 8, HENRY_J_CULVER = 9, MAX = 10, CHILLICUT = 11,
    PROFESSOR_JEFFERSON = 12,
}
E.NotebookOption = { CURRENT_RUN = 0, TIPS_AND_CLUES = 1, CONTACTS = 2, MR_JOHNSONS = 3, SHADOWRUNNERS = 4 }
E.NotebookBoundary = { EVENT_GATES_UNRESOLVED = 0, TIPS_UNRESOLVED = 1,
                       CURRENT_RUN_UNRESOLVED = 2, CONTACTS_UNRESOLVED = 3,
                       SHADOWRUNNERS_UNRESOLVED = 4,
                       MR_JOHNSON_UNRESOLVED = 5 }
E.MenuMessage = { OUT_OF_AMMO = 1, ITEM_NO_CLIPS = 2, NO_PARTY = 3, RELOADED = 4, EXCHANGE_COMPLETE = 5, CANNOT_DISCARD = 6,
                  CANNOT_TRADE = 7, AUTOMATIC_USE = 8, FIRST_AID_USED = 9, SLAP_PATCH_USED = 10, NOT_INJURED = 11,
                  INSUFFICIENT_KARMA = 12, MAGE_ONLY = 13, NOT_RAISABLE = 14, MAX_LEVEL = 15, NO_CURRENT_RUN = 16,
                  NO_CYBERDECK = 17, GROUP_ITEMS = 18, MR_JOHNSON_DETAIL = 19, MAGICAL_DEFENSE = 20,
                  FUNCTION_ABORTED = 21, SAVE_OUTSIDE_ONLY = 22, SAVE_IN_COMBAT = 23, GAME_SAVED = 24,
                  LOAD_EMPTY = 25, LOAD_OK = 26,
                  DECK_NO_SLOTS = 27, DECK_NO_MEMORY = 28, NOT_ON_RUN = 29, RUN_COMPLETE = 30, NO_DATAFILES = 31,
                  RETREAT_COMBAT = 32, RETREAT_NO_NODE = 33,
                  NOTEBOOK_CONTACT_DETAIL = 34, NOTEBOOK_SHADOWRUNNER_DETAIL = 35 }   -- Detail waits share ROM 0xF312 edge loop [C]


-- StoryFacts are named gameplay concepts. The host persistence adapter maps
-- these identities to the original save representation; Lua does not expose
-- storage positions, trigger registers, or ROM command numbers.
-- ROM addresses document where each fact is sourced. Names marked [H]
-- remain readings rather than confirmed labels.
E.StoryFact = {
  MOTEL_BILL_PAID = "motel_bill_paid",                 -- payment at 0x21410 [C site][H name]
  TARISLAR_ASKED_SHALE = "tarislar_asked_shale",       -- question at 0xF49FC [C]
  OWLFEATHER_ASKED = "owlfeather_asked",               -- topic at 0xF4B68 [C]
  ARAGORN_FOUND = "aragorn_found",                     -- service at 0x53C96 [C]
  ARAGORN_FREED_TOLD = "aragorn_freed_told",           -- follow-up at 0x53D4E [C]
  SHAMAN_MET = "shaman_met",                           -- conversation at 0xF4BD8 [C]
  SHAMAN_ITEM4_GIVEN = "shaman_item4_given",           -- service at 0x53DD0 [C]
  SHAMAN_PELT_GIVEN = "shaman_pelt_given",             -- service at 0x53E38 [C]
  SERPENT_SCALE_TAKEN = "serpent_scale_taken",         -- activity at 0x53F50 [C]
  SHAMAN_TASKS_DONE = "shaman_tasks_done",             -- service at 0x53EA8 [C]
  MICHAEL_ALIAS_LEARNED = "michael_alias_learned",     -- dialogue at 0xF5414 [C site][H name]
  MAKO_CLUB_LEAD = "mako_club_lead",                   -- Big Rhino info and Club entry at 0x23222/0x225D2 [C]
  MAKO_DEFEATED = "mako_defeated",                     -- encounter at 0x53FFC [C]
  RENRAKU_MAP_OVERLAY = "renraku_map_overlay",         -- service at 0x540F8 [C]
  MICHAEL_MISSION_TOLD = "michael_mission_told",       -- handler at 0x2193A [C site][H name]
  CYBERHEART_SAFE = "cyberheart_safe",                 -- service at 0x541D8 [C]
  OGAMI_LEFT = "ogami_left",                           -- departure at 0x5427A [C]
  ITO_FIGHT_WON = "ito_fight_won",                     -- encounter at 0x54286 [C]
  RITUAL_OF_BINDING = "ritual_of_binding",             -- cmd1B selector 0x11 sets bit17 via 0x2196C [C site][H name]
  RED_BUFFALO_WOMAN = "red_buffalo_woman",             -- service at 0x5435C sets bit18 via 0x2196C [C]
  ILENE_MET = "ilene_met",                             -- activity at 0x54402 sets bit19 [C]
  GILLIAN_INITIATION = "gillian_initiation",           -- cmd37 selector 0x14 sets bit20 via 0x2196C [C site][H name]
  GARDEN_APTS_ENTERED = "garden_apts_entered",         -- service at 0x5456E [C]
  LANDMARK_MAP_TAKEN = "landmark_map_taken",           -- service at 0x5463C [C]
  HOLOPIX_SHOWN = "holopix_shown",                     -- command handler at 0x21EF8, before page 0x111006 [C]
  MEDICINE_LODGE_TURNED_AWAY = "medicine_lodge_turned_away", -- service at 0x1FDEA; Seattle General 0x1F89E/0x2264E gate the "I've found Stark" pages on it [C site][H name]
  HOSPITAL_VISITED = "hospital_visited",               -- Seattle General 0x1F8C2/0x2267C set it when Stark is admitted [C site][H name]
  RENRAKU_MAP_SHOWN = "renraku_map_shown",             -- dialogue at 0x2203E [C]
  BOTH_MAPS_SHOWN = "both_maps_shown",                 -- dialogue at 0x2205C [C]
  POST_ITO_BRIEFED = "post_ito_briefed",               -- dialogue at 0x21F58 [C site][H name]
  HEART_DELIVERED = "heart_delivered",                 -- service at 0x1F940 [C]
  FROSTY_MET = "frosty_met",                           -- handler at 0x21FD6 [C]
}

E.StoryFlagBit = {
  MOTEL_BILL_PAID = 0, -- FFFC1E bit 0 enables cab service after the Stoker payment callback [C: 0x21410, 0x20714]
  SHAMAN_MET = 5, -- FFFC1E bit 5 set by Spirit Eyes first contact [C: Scene-4 record 96 / 0x53D5A]
  TARISLAR_ASKED_SHALE = 1, -- FFFC1E bit 1 set by Inn command 0x16 at 0x218BC [C]
  OWLFEATHER_ASKED = 2, -- FFFC1E bit 2 set by Owlfeather command 0x17 at 0x53C50 [C]
  ARAGORN_FOUND = 3, -- FFFC1E bit 3 set by the Scene-34 contact at 0x53C96 [C]
  ARAGORN_FREED_TOLD = 4, -- FFFC1E bit 4 set by return-service command 0x19 at 0x53D4E [C]
  MICHAEL_ALIAS_LEARNED = 10, -- FFFC1E bit 10 set by Boris command 0x2B at 0x21B82 [C]
  SHAMAN_ITEM4_GIVEN = 6, -- FFFC1E bit 6, set by the b6 Horn service at 0x53DCA [C]
  SHAMAN_PELT_GIVEN = 7, -- FFFC1E bit 7, set by the b7 pelt service at 0x53E08 [C]
  SERPENT_SCALE_TAKEN = 8, -- FFFC1E bit 8, set by Scene-47 handler 0x53F50 [C]
  MICHAEL_MISSION_TOLD = 13, -- FFFC1E bit 13, set by Caleb handler 0x2193A [C]
  RITUAL_OF_BINDING = 17, -- FFFC1E bit 17, set by command 0x1B at 0x2196C [C]
  RED_BUFFALO_WOMAN = 18, -- FFFC1E bit 18, set by service at 0x5435C [C]
  ILENE_MET = 19, -- FFFC1E bit 19, set by Scene-20 activity at 0x54402 [C]
  GILLIAN_INITIATION = 20, -- FFFC1E bit 20, set by command 0x37 at 0x21E58 [C]
  MEDICINE_LODGE_TURNED_AWAY = 24, -- FFFC1E bit 24, first Stark location visit at 0x1FDEA [C]
  HOSPITAL_VISITED = 25, -- FFFC1E bit 25, set after Stark is admitted at 0x1F8C2 [C]
  HOLOPIX_SHOWN = 23, -- FFFC1E bit 23, set by Seattle holopix handler 0x21EF8 [C]
  SHAMAN_TASKS_DONE = 9, -- FFFC1E bit 9 set after final scale handoff at 0x53EA8 [C]
  FROSTY_MET = 30, -- FFFC1E bit 30 set by command 0x44 at 0x21FD0 [C]
  OGAMI_LEFT = 15, -- FFFC1E bit 15 set after Scene-0 event 3 shows Ogami left for Matchstick at 0x54222/0x5427A [C]
  GARDEN_APTS_ENTERED = 21, -- FFFC1E bit 21 set on first visit at 0x5456E [C]
  ITO_FIGHT_WON = 16, -- FFFC1E bit 16 set by the Ito encounter callback at 0x54286 [C]
  RENRAKU_MAP_SHOWN = 26, -- FFFC1E bit 26 set by the map dialogue at 0x2203E [C]
  BOTH_MAPS_SHOWN = 27, -- FFFC1E bit 27 set by the map dialogue at 0x2205C [C]
  POST_ITO_BRIEFED = 28, -- FFFC1E bit 28 set by the briefing dialogue at 0x21F58 [C]
}

-- Transient field-mode state exposed through gameplay meaning. The host maps
-- these IDs to saved fields; scripts do not name FFFC30 bit positions.
E.FieldModeFact = {
  -- Boris's Michael handler sets this at 0x21B82; Mako's result callback
  -- clears it at 0x54036. Its broader narrative role is [H].
  BORIS_FOLLOWUP_PENDING = "field.boris_followup_pending",
  -- The Mako callback sets this immediately before returning its result page
  -- at 0x5403E/0x5405E [C].
  MAKO_RESULT_CALLBACK_APPLIED = "field.mako_result_callback_applied",
}

-- FFFC30 bit indices used by gameplay handlers. Tarislar command 0x14 at
-- 0x21872..0x21886 encodes bits 2/4/5/6/8; Boris command 0x2B at 0x21B82
-- sets bit 20, while command 0x3B at 0x21EB0 clears bit 8 and sets bits 9/11;
-- command 0xE6 at 0x24982 encodes bit 23 (`08 81 00 17`). These are indices,
-- not bit masks.
E.FieldModeFlagBit = {
  BIT_0 = 0,
  BIT_1 = 1,
  -- ROM 0x1F878 tests this recognition flag; the Seattle holopix action at
  -- 0x21EF8 clears it after the player shows Ivanna the image.
  SEATTLE_HOLOPIX_RECOGNITION = 3,
  BIT_2 = 2,
  BIT_3 = 3,
  BIT_4 = 4,
  BIT_5 = 5,
  BIT_6 = 6,
  BIT_7 = 7,
  BIT_8 = 8,
  BIT_9 = 9,
  BIT_10 = 10, -- ROM 0x21ED0 sets the Owlfeather search marker [C]
  BIT_11 = 11,
  BIT_12 = 12, -- Mortimer's Aragorn answer at 0x2323A selects Salish entry [C]
  BIT_13 = 13, -- ROM 0x53C90 clears lead bits and sets this marker [C]
  BIT_14 = 14, -- ROM 0x53D32 marks Aragorn's return to Salish [C]
  BIT_15 = 15, -- Spirit Eyes first-contact marker at 0x53D78 [C]
  BIT_16 = 16, -- Spirit Eyes first-contact marker at 0x53D7C [C]
  BIT_17 = 17, -- Gargoyle Horn turn-in marker at 0x53DE4 [C]
  BIT_18 = 18, -- Hell Hound pelt turn-in marker at 0x53E4C [C]
  BIT_28 = 28, -- Sinsearach first-audience command 0x1B at 0x21902 [C]
  BIT_29 = 29, -- Sinsearach first-audience command 0x1B at 0x21902 [C]
  BIT_30 = 30, -- Sinsearach gate command 0x44 at 0x21FD0 [C]
  BIT_31 = 31, -- Scene-20 Ilene activity clears this at 0x54402 [C]
  BIT_20 = 20,
  BIT_23 = 23,
  BIT_24 = 24, -- Ito encounter callback clears FFFC30 bit 24 at 0x542D0 [C]
  BIT_27 = 27, -- Ito encounter callback clears FFFC30 bit 27 at 0x542D8 [C]
  RENRAKU_HEADHUNTER_TOLD = 25, -- command 0x92 at 0x23328 (`08 C1 00 19`) [C]
}

-- Command 0xE6 at 0x24992 sets FFFC34 bit 4 (`08 C1 00 04`).
E.FieldModeEffectFlagBit = {
  ILENE_INFORMATION_HEARD = 0, -- command 0x91 at 0x23310 (`08 C1 00 00`) [C]
  ILENE_ACTIVITY_FOLLOWUP = 1, -- Scene-20 Ilene activity sets bit 1 at 0x54402 [C]
  BIT_2 = 2, -- Command 0x37 sets FFFC34 bit 2 at 0x21E38 [C]
  BIT_3 = 3, -- Commands 0x36/0x37 clear FFFC34 bit 3 [C]
  BIT_4 = 4,
  BIT_15 = 15, -- Ito encounter callback sets FFFC34 bit 15 at 0x542E8 [C]
  FROSTY_HARLEQUIN_EXPOSITION = 5, -- Command 0x49 at 0x220EA sets FFFC34 bit 5 [C]
  GARDEN_APTS_FIRST_ENTRY = 6, -- Command 0x45 at 0x21FFC sets FFFC34 bit 6 [C]
  HARLEQUIN_NO_ITO_INFORMATION = 7, -- Command 0x40 at 0x21F40 sets FFFC34 bit 7 [C]
  HARLEQUIN_NO_RENRAKU_MAP_INFORMATION = 8, -- No-map branch at 0x220CC sets FFFC34 bit 8 [C]
  RENRAKU_MAP_OVERLAY_GRANTED = 9, -- Renraku safe handler 0x540D6 sets FFFC34 bit 9 [C]
  BIT_16 = 16, -- Renraku safe handler 0x540D6 clears FFFC34 bit 16 [C]
  BIT_17 = 17, -- Renraku safe handler 0x540D6 clears FFFC34 bit 17 [C]
  RENRAKU_MAP_EXPLAINED = 12, -- One-map command 0x47 at 0x22072 sets FFFC34 bit 12 [C]
  TOMB_MAPS_EXPLAINED = 14, -- Paired-map dialogue command 0x47 at 0x22072 sets FFFC34 bit 14 [C]
  -- Seattle General 0x1F8B4/0x22664 clear bit 18 and 0x1F8B8/0x22668 set
  -- bit 19 when Stark is admitted; 0x1F918 clears bit 20 at the heart
  -- turn-in. They gate Notebook tips 51/52/53.
  STARK_DYING_TIP = 18,
  STARK_HEART_FAILING_TIP = 19,
  CYBERHEART_CARRIED_TIP = 20,
}

E.FieldInteractionMode = {
  CITY_STREET_TAXI = 0, -- Taxi-arrival mode clear at 0x136DE routes street event 31 [C]
  CAVE_EXIT_ENABLED = 1, -- Setup setter writes FFDF40 world_mode; ROM 0x1651E needs it clear for event 8 [C]
  TERRAIN_MARKER_SWAP = 2, -- ROM 0xEE86 swaps the FFE185th 0xDA tile to 0x9A only with FFDF40 == 2 [C]
}

-- ROM 0xB918 compares FFDF64's sampled byte before publishing FFE178.
E.TerrainCollisionByte = {
  SAFE_MARK_NO_AWARD = 0xDA, -- FFDF64 low byte at ROM 0xB918 [C]
}

-- ROM 0xB920 tests FFFC1C bit 7 before publishing FFE178.
E.WorldEffectControlBit = {
  SAFE_MARK_NO_AWARD = 7, -- FFFC1C bit 7 at ROM 0xB920 [C]
}

E.FieldAuxiliaryFlagBit = {
  SHAMAN_RITUAL_STAGE_0 = 0, -- Spirit Eyes first contact at 0x53D80 [C]
  SHAMAN_RITUAL_STAGE_1 = 1, -- Gargoyle Horn turn-in at 0x53E08 [C]
  SHAMAN_RITUAL_STAGE_2 = 2, -- Hell Hound pelt turn-in at 0x53E7A [C]
  ILENE_TIP_76 = 12, -- Scene-20 Ilene activity clears Notebook tip 76 at 0x54440 [C]
  ILENE_TIP_77 = 13, -- Scene-20 Ilene activity clears Notebook tip 77 at 0x54440 [C]
}

E.JohnsonContactFee = {
  CALEB_INFORMATION = 2000, -- commands 0x51/0x52 load `00 00 07 D0` at 0x221E8/0x22214 [C]
}

-- FFFC38 bits as Notebook tip flag indices (64 + bit). Seattle General's
-- heart turn-in clears bits 2/3/11 at 0x1F928..0x1F930 (tips 67/68/76).
E.NotebookTipFlagBit = {
  BIT_64 = 64, -- Ito encounter callback clears FFFC38 bit 0 at 0x54300 [C]
  FUCHI_HEART_TRANSPORT_MEMO = 66,
  FUCHI_HEART_STORAGE_MEMO = 67,
  FUCHI_HEART_ESCORT_MEMO = 75,
}

-- FFFC2A Notebook shadowrunner record bits. Seattle General 0x1F908 sets
-- bit 9 (record 9, Stark) at the heart turn-in.
E.NotebookShadowrunnerBit = {
  STARK = 9,
}

-- Notebook entries are content identities. The host owns their save encoding.
E.NotebookTip = {
  -- Entry 81 is Renraku's report locating the Feathered Serpent in the
  -- Sinsearach Caves; the third pointer table begins at 0xC2816 [C].
  RENRAKU_SERPENT_LOCATION = "notebook_tip.renraku_serpent_location",
}

-- Persistent Johnson contact knowledge. The host maps these IDs to the save
-- representation; gameplay code does not address FFFC27 bit positions.
E.JohnsonFact = {
  -- Notebook row gate for Julius at 0xF482; the writer is unresolved [C].
  JULIUS_KNOWN = "johnson.julius_known",
  MORTIMER_KNOWN = "johnson.mortimer_known", -- Pocket Secretary contact row at 0xF4AC [C]
  CALEB_KNOWN = "johnson.caleb_known", -- Pocket Secretary contact row at 0xF500 [C]
  -- Caleb's first-contact branch at 0x20A78 [C].
  CALEB_FIRST_MEETING_SEEN = "johnson.caleb_first_meeting_seen",
  -- Vigore's alternate response is read by the question builder at 0x22F90 [C].
  VIGORE_ALTERNATE_RESPONSE_AVAILABLE = "johnson.vigore_alternate_response_available",
}

-- FFE186 tomb-run state (native field host byte). 0x545A6 writes 1 after the
-- tomb-departure prompt; 0x0986 promotes nonzero to 2 on the next field
-- transition; 0x1DDBE promotes 2 to 3. 0x167F0 selects Scene 54 for 1 and
-- Scene 55 otherwise [C].
E.FieldSceneRuntimeState = {
  IDLE = 0,
  TOMB_DEPARTURE = 1,
  TOMB_ANTECHAMBER = 2,
  TOMB_ENDING = 3,
}
E.TitleSetup = { ACTION = { PREPARE_SCENE_RESOURCES = 1, LOAD_TITLE_RESOURCES = 2, LOAD_TITLE_FONT = 3, ADVANCE_PALETTE = 4 }, PALETTE = { BITS = 0x0D, FRAMES = 17 }, TEXT_ACTION = { PROMPT_VARIANT_A = 1, PROMPT_VARIANT_B = 2, COPYRIGHT = 3 } } -- ROM 0x1D7A and 0x1DCA/0x1DE0/0x1DF6 [C].
return E
