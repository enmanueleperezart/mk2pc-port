// Command list data (MK2 arcade, version 3.1 moves). Input syntax: tokens separated by spaces:
//   F B U D = directions (towards / away from the opponent, up, down); LP HP LK HK BL = buttons; + = simultaneous;
//   {TEXT} = small note (use _ for spaces). Source: MKKomplete move lists (icemantraveler.github.io/mkksg) and the MKII FAQ rev. 16.
#pragma once
struct CmdMove { const char *name, *input, *dist; };
struct CmdFighter { const char *name; const CmdMove *special; int nspecial; const CmdMove *finish; int nfinish; };

#define CM(a) a, (int)(sizeof(a) / sizeof(a[0]))
// ---- Liu Kang
static const CmdMove CM_LIU_S[] = {{"High Fireball", "F F HP", "ALSO IN AIR"}, {"Low Fireball", "F F LP", ""}, {"Flying Kick", "F F HK", ""}, {"Bicycle Kick", "{HOLD_4_S} LK {RELEASE}", ""}};
static const CmdMove CM_LIU_F[] = {{"Fatality: Uppercut", "{HOLD} BL F U B D F", "SWEEP"}, {"Fatality: Dragon", "D F B B HK", "CLOSE"}, {"Babality", "D D F B LK", "ANYWHERE"}, {"Friendship: Disco", "F B B B LK", "ANYWHERE"}, {"Stage Fatality", "B F F LK", "CLOSE (TOMB / PIT II)"}};
// ---- Kung Lao
static const CmdMove CM_LAO_S[] = {{"Hat Throw", "B F LP", "U/D TO AIM"}, {"Teleport", "D U", "FAST"}, {"Dive Kick", "D + HK", "IN AIR"}, {"Whirlwind Spin", "{HOLD} BL U U {RELEASE} LK", "REPEAT LK"}};
static const CmdMove CM_LAO_F[] = {{"Fatality: Hat Decap", "{HOLD} LP B F {RELEASE}", "FULL SCREEN"}, {"Fatality: Body Slice", "F F F LK", "SWEEP"}, {"Babality", "B B F F HK", "ANYWHERE"}, {"Friendship: Magic Trick", "B B B D HK", "ANYWHERE"}, {"Stage Fatality", "F F F HP", "CLOSE (TOMB / PIT II)"}};
// ---- Johnny Cage
static const CmdMove CM_CAGE_S[] = {{"High Green Orb", "F D B HP", ""}, {"Low Green Orb", "B D F LP", ""}, {"Shadow Kick", "B F LK", ""}, {"Split Punch", "LP + BL", "CLOSE"}, {"Shadow Uppercut", "B D B HP", ""}};
static const CmdMove CM_CAGE_F[] = {{"Fatality: Decap Uppercut", "F F D U", "CLOSE"}, {"Fatality: Torso Rip", "D D F F LP", "CLOSE"}, {"Babality", "B B B HK", "ANYWHERE"}, {"Friendship: Autograph", "D D D D HK", "ANYWHERE"}, {"Stage Fatality", "D D D HK", "CLOSE (TOMB / PIT II)"}};
// ---- Reptile
static const CmdMove CM_REP_S[] = {{"Acid Spit", "F F HP", ""}, {"Forceball", "B B LP + HP", ""}, {"Slide", "B + LP + LK + BL", ""}, {"Invisibility", "{HOLD} BL U U D + HP", ""}};
static const CmdMove CM_REP_F[] = {{"Fatality: Yummy!", "B B D LP", "HALF SCREEN"}, {"Fatality: Invisible Slice", "{INVISIBLE} F F D HK", "CLOSE"}, {"Babality", "D B B LK", "ANYWHERE"}, {"Friendship: Reptile Doll", "B B D LK", "ANYWHERE"}, {"Stage Fatality", "D F F BL", "CLOSE (TOMB / PIT II)"}};
// ---- Sub-Zero
static const CmdMove CM_SUB_S[] = {{"Freeze", "D F LP", ""}, {"Slide", "B + LP + LK + BL", ""}, {"Ground Freeze", "D B LK", ""}};
static const CmdMove CM_SUB_F[] = {{"Fatality: Ice Shatter 1", "F F D HK", "SWEEP"}, {"  then", "F D F F HP", "CLOSE"}, {"Fatality: Ice Grenade", "{HOLD} LP B B D F {RELEASE}", "FULL SCREEN"}, {"Babality", "D B B HK", "ANYWHERE"}, {"Friendship: Sub-Zero Doll", "B B D HK", "ANYWHERE"}, {"Stage Fatality", "D F F BL", "CLOSE (TOMB / PIT II)"}};
// ---- Shang Tsung
static const CmdMove CM_SHA_S[] = {{"Single Flaming Skull", "B B HP", ""}, {"Double Flaming Skulls", "B B F HP", ""}, {"Triple Flaming Skulls", "B B F F HP", ""}};
static const CmdMove CM_SHA_F[] = {{"Fatality: Inner-Ear Explosion", "{HOLD_2_S} HK {RELEASE}", "SWEEP"}, {"Fatality: Soul Steal", "{HOLD} BL U D U + LK", "CLOSE"}, {"Fatality: Kintaro Morph", "{HOLD_30_S} LP {RELEASE}", "SWEEP"}, {"Babality", "B F D HK", "ANYWHERE"}, {"Friendship: Rainbow", "B B D F HK", "ANYWHERE"}, {"Stage Fatality (Pit II)", "{HOLD} BL D D U {RELEASE} D", "CLOSE"}};
// ---- Kitana
static const CmdMove CM_KIT_S[] = {{"Fan Swipe", "B + HP", ""}, {"Fan Throw", "F F LP + HP", "ALSO IN AIR"}, {"Fan Lift", "B B B HP", ""}, {"Square Wave Punch", "F D B HP", ""}};
static const CmdMove CM_KIT_F[] = {{"Fatality: Kiss of Death", "{HOLD} LK F F D F {RELEASE}", "CLOSE"}, {"Fatality: Fan Decap", "BL BL BL HK", "CLOSE"}, {"Babality", "D D D LK", "ANYWHERE"}, {"Friendship: Cake", "{HOLD} BL D D D U + LK", "ANYWHERE"}, {"Stage Fatality", "F D F HK", "CLOSE (TOMB / PIT II)"}};
// ---- Jax
static const CmdMove CM_JAX_S[] = {{"Energy Wave", "F D B HK", ""}, {"Gotcha Grab", "F F LP", "REPEAT LP"}, {"Multi-Slam", "HP HP HP", "ON THROW"}, {"Ground Pound", "{HOLD_3_S} LK {RELEASE}", ""}, {"Backbreaker", "BL", "IN AIR, CLOSE"}};
static const CmdMove CM_JAX_F[] = {{"Fatality: Arm Rip", "BL BL BL BL LP", "SWEEP"}, {"Fatality: Head Smash", "{HOLD} LP F F F {RELEASE}", "CLOSE"}, {"Babality", "{HOLD} BL D U D U LK", "ANYWHERE"}, {"Friendship: Paper Dolls", "{HOLD} BL D D U U LK", "ANYWHERE"}, {"Stage Fatality", "{HOLD} BL U U D LK", "CLOSE (TOMB / PIT II)"}};
// ---- Mileena
static const CmdMove CM_MIL_S[] = {{"Sai Throw", "{HOLD_2_S} HP {RELEASE}", "ALSO IN AIR"}, {"Teleport Kick", "F F LK", ""}, {"Ground Roll", "B B D HK", ""}};
static const CmdMove CM_MIL_F[] = {{"Fatality: Sai Stabs", "F B F LP", "CLOSE"}, {"Fatality: Man-Eater", "{HOLD_3_S} HK {RELEASE}", "CLOSE"}, {"Babality", "D D D HK", "ANYWHERE"}, {"Friendship: Flower", "{HOLD} BL D D D U + HK", "ANYWHERE"}, {"Stage Fatality", "F D F LK", "CLOSE (TOMB / PIT II)"}};
// ---- Baraka
static const CmdMove CM_BAR_S[] = {{"Blade Swipe", "B + HP", ""}, {"Blade Spark", "D B HP", ""}, {"Blade Fury", "B B B LP", ""}, {"Double Kick", "HK HK", "CLOSE, FAST"}};
static const CmdMove CM_BAR_F[] = {{"Fatality: Blade Decap", "B B B B HP", "CLOSE"}, {"Fatality: Blade Lift", "B F D F LP", "CLOSE"}, {"Babality", "F F F HK", "ANYWHERE"}, {"Friendship: Present", "{HOLD} BL U F F HK", "ANYWHERE"}, {"Stage Fatality", "F F D HK", "CLOSE (TOMB / PIT II)"}};
// ---- Scorpion
static const CmdMove CM_SCO_S[] = {{"Spear", "B B LP", ""}, {"Teleport Punch", "D B HP", "ALSO IN AIR"}, {"Air Throw", "BL", "IN AIR, CLOSE"}, {"Leg Takedown", "F D B LK", ""}};
static const CmdMove CM_SCO_F[] = {{"Fatality: Spear Slice", "{HOLD} HP D F F F {RELEASE}", "CLOSE"}, {"Fatality: Toasty!", "{HOLD} BL U U HP", "SWEEP"}, {"Fatality: Toasty!!", "{HOLD} BL D D U U HP", "ANYWHERE"}, {"Babality", "D B B HK", "ANYWHERE"}, {"Friendship: Scorpion Doll", "B B D HK", "ANYWHERE"}, {"Stage Fatality", "D F F BL", "CLOSE (TOMB / PIT II)"}};
// ---- Raiden
static const CmdMove CM_RAI_S[] = {{"Lightning Bolt", "D F LP", ""}, {"Torpedo", "B B F", "ALSO IN AIR"}, {"Teleport", "D U", "FAST"}, {"Electric Grab", "{HOLD_3_S} HP {RELEASE}", "CLOSE"}};
static const CmdMove CM_RAI_F[] = {{"Fatality: Electrocution", "{HOLD_3_S} LK {RELEASE} LK + BL", "CLOSE, REPEAT"}, {"Fatality: Explosive Uppercut", "{HOLD_10_S} HP {RELEASE}", "CLOSE"}, {"Babality", "{HOLD} BL D D U + HK", "ANYWHERE"}, {"Friendship: Kidd Thunder", "D B F HK", "ANYWHERE"}, {"Stage Fatality", "{HOLD} BL U U U HP", "CLOSE (TOMB / PIT II)"}};
// ---- Common to every fighter
static const CmdMove CM_ALL_S[] = {{"Uppercut", "D + HP", ""}, {"Foot Sweep", "B + LK", ""}, {"Roundhouse Kick", "B + HK", ""}, {"Throw", "LP", "CLOSE"}, {"Knee", "LK", "CLOSE"}, {"Crouched Block", "D + BL", ""}, {"Flying Punch", "U + LP", "IN AIR (U, UF, UB)"}, {"Flying Kick", "U + LK", "IN AIR (U, UF, UB)"}};
static const CmdMove CM_ALL_F[] = {{"Stage Fatality (Dead Pool)", "{HOLD} LP + LK D + HP", "CLOSE"}, {"Babality / Friendship", "{DO_NOT_USE_HP_IN_THE_LAST_ROUND}", ""}};

// Order = the character select grid (left to right, top to bottom), then the common moves.
static const CmdFighter CMD_FIGHTERS[13] = {
    {"LIU KANG", CM(CM_LIU_S), CM(CM_LIU_F)}, {"KUNG LAO", CM(CM_LAO_S), CM(CM_LAO_F)}, {"JOHNNY CAGE", CM(CM_CAGE_S), CM(CM_CAGE_F)}, {"REPTILE", CM(CM_REP_S), CM(CM_REP_F)},
    {"SUB-ZERO", CM(CM_SUB_S), CM(CM_SUB_F)}, {"SHANG TSUNG", CM(CM_SHA_S), CM(CM_SHA_F)}, {"KITANA", CM(CM_KIT_S), CM(CM_KIT_F)}, {"JAX", CM(CM_JAX_S), CM(CM_JAX_F)},
    {"MILEENA", CM(CM_MIL_S), CM(CM_MIL_F)}, {"BARAKA", CM(CM_BAR_S), CM(CM_BAR_F)}, {"SCORPION", CM(CM_SCO_S), CM(CM_SCO_F)}, {"RAIDEN", CM(CM_RAI_S), CM(CM_RAI_F)},
    {"COMMON", CM(CM_ALL_S), CM(CM_ALL_F)}};
// Internal character id (RAM word 0x6b38 = player 1) -> index in CMD_FIGHTERS
static const int CMD_FROM_ID[12] = {1, 0, 2, 9, 6, 8, 5, 11, 4, 3, 10, 7};
