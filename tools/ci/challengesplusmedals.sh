#!/bin/bash
# challengesplusmedals.sh - Challenges+ medal stars, bonus requirements and 16 sims.
#
# The importer check regenerates the Plus C datasets from the 30 template docs
# and diffs them, which validates the bonus field, requirement IDs, value types,
# 8-16 sim rows and every C identifier. The source gates below pin the runtime
# wiring that a doc diff cannot see: the Plus-only sim extension, the
# team-aggregated grader, the save and MATCH_END bit packing, the star tint and
# the end-game panels.
#
# Patterns use grep -F where they contain brackets, so a check cannot pass or
# fail on an escaping accident.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src
PORT=$ROOT/port
TOOLS=$ROOT/tools
IMPORTER=$TOOLS/ci/challengesplus_import.py
DOCS=$ROOT/ImperfectDark-Docs/challenges+

fail() { echo "challengesplusmedals: $*"; exit 1; }
pass() { echo "challengesplusmedals: ok - $*"; }

count() { grep -cF -- "$2" "$1"; }

python3 "$IMPORTER" --check "$ROOT" || fail 'docs out of sync with generated C'
pass '30 templates parse and match the generated datasets'

CHAL=$SRC/game/challenge.c
CFG=$SRC/game/mpconfigsplus.c
HDR=$SRC/include/game/challenge.h
SETUP=$SRC/game/mplayer/setup.c
MP=$SRC/game/mplayer/mplayer.c
GF=$SRC/game/gamefile.c
NS=$PORT/src/net/netsession.c
INGAME=$SRC/game/mplayer/ingame.c
MPSTATS=$SRC/game/mpstats.c
LV=$SRC/game/lv.c

# --- description panel -------------------------------------------------------
grep -qF 'Bonus - Finish Time' "$CFG" || fail 'tier description not generated from the template'
grep -qF 'Perfect - ' "$CFG" || fail 'perfect tier not described in the panel'
[ "$(count "$CFG" 'char g_MpPlusTierDescriptions[30][4][320]')" -eq 1 ] || fail 'per-tier descriptions not generated'

# The description scrollables are unscrollable, so they must be tall enough to
# show every bonus line without clipping.
[ "$(count "$SETUP" 'PAL ? 0x78 : 0x68')" -eq 4 ] || fail 'challenge description panels not tall enough'
grep -q 'challengeTierTabsMenuHandler' "$SETUP" || fail 'offline tier tabs handler missing'
NETLOBBY=$ROOT/port/src/netlobbymenu.c
grep -q 'challengeTierTabsMenuHandler' "$NETLOBBY" || fail 'online lobby tier tabs missing'
grep -qF 'challengeSetPreviewIndex(index);' "$NETLOBBY" || fail 'lobby description shows a stale challenge'
grep -qF 'PAL ? 0x78 : 0x68' "$NETLOBBY" || fail 'lobby description panel too short for bonus lines'
grep -qF 'challengeTimeLimitNoteMenuHandler' "$SETUP" || fail 'time-limit note missing from offline list'
grep -qF 'challengeTimeLimitNoteMenuHandler' "$NETLOBBY" || fail 'time-limit note missing from lobby picker'
grep -qF '"Silver or above:"' "$CHAL" || fail 'time-limit note wording missing'
grep -qF '"finish within the time limit."' "$CHAL" || fail 'time-limit note second line missing'
grep -qF 'dialog->y + dialog->height + 3' "$CHAL" || fail 'time-limit note not drawn as its own panel below the dialog'
pass 'full descriptions with every bonus tier, offline and in the online lobby'

# --- requirement registry and generated arrays -------------------------------
grep -q 'enum challengebonusrequirement' "$HDR" || fail 'no requirement registry'
grep -qF 'CHALBONUS_FINISH_TIME' "$HDR" || fail 'registry incomplete'
grep -qF 'g_MpChallengeBonusPlus' "$HDR" || fail 'bonus table not declared'
grep -qF 'g_MpPlusScoreLimits[30][4]' "$HDR" || fail 'per-player-count score goals not declared'
grep -qF 'g_MpPlusExtraSims' "$HDR" || fail 'extra sim array not declared'
grep -qF 'g_MpPlusExtraBotNames' "$HDR" || fail 'extra bot names not declared'
grep -qF 's32 challengeHumanCount(void)' "$HDR" || fail 'no human-count helper for the tiers'
grep -qF 'struct challengebonus g_MpChallengeBonusPlus[30]' "$CFG" || fail 'bonus table not generated'
grep -qF 'struct mpconfigsim g_MpPlusExtraSims[30][8]' "$CFG" || fail 'extra sim array not generated'
grep -qF 'u8 g_MpChallengesPlusConverted[30]' "$CFG" || fail 'converted flags not generated'
grep -qF 'u8 g_MpPlusStartArmed[30]' "$CFG" || fail 'start armed setting not generated'
[ "$(count "$CFG" '{ CHALBONUS')" -eq 30 ] || fail 'not all 30 challenges have a bonus record'
pass 'registry, per-tier goals and generated arrays'

# Only a template renamed to the numbered format may appear in the Plus
# list, so the author converts challenges one at a time.
[ "$(count "$CHAL" 'return challengePlusConverted(challengeindex);')" -eq 3 ] || fail 'Plus list not gated on converted docs'
pass 'unconverted entries stay out of the Plus lists'

# --- 16 configurable sims ----------------------------------------------------
grep -q 'void challengeApplyPlusSims' "$CHAL" || fail 'no Plus sim apply'
grep -qF 'challengeApplyPlusSims();' "$CHAL" || fail 'Plus sims not applied at match start'
grep -qF 'g_ChallengeMode ? MAX_BOTS_CONFIG + 8 : MAX_BOTS_CONFIG' "$CHAL" || fail 'sim count not widened for Plus'
grep -qF '&g_MpPlusExtraSims[challengeindex][i - MAX_BOTS_CONFIG]' "$CHAL" || fail 'extra sims not checked for unlocks'
grep -qF 'sizeof(struct mpconfig) == 116' "$MP" || fail 'ROM config layout assert removed'
grep -qF 'sizeof(struct mpstrings) == 320' "$MP" || fail 'ROM strings layout assert removed'
pass '16 sims wired without growing the ROM structs'

# --- team-aggregated grader --------------------------------------------------
grep -q 'void challengeEvaluateBonus' "$CHAL" || fail 'no grader'
grep -qF 'challengeEvaluateBonus(' "$MP" || fail 'grader not called at match end'
grep -q 'netChallengeRecordTier' "$MP" || fail 'grader does not use the room tier'
grep -qF 'challengeSetMedal(g_MpChallengeIndex, tier, g_ChallengeMedalLevel)' "$NS" || fail 'host keeps bronze while the client gets the graded star'
grep -qF 'g_ChallengeMedalLevel = (s_End.challenge & 1) ? medal : 0' "$NS" || fail 'client does not show the host verdict'
grep -q 'g_ChallengeClientVerdict =' "$NS" || fail 'client verdict not carried to the end screen'
grep -qF 'challengeIsChallengeComplete()' "$INGAME" || fail 'end screen ignores the client verdict'
grep -qF 'mpchr->team != 0' "$CHAL" || fail 'grader does not filter team 0'
grep -qF 'setCurrentPlayerNum(i)' "$CHAL" || fail 'grader does not switch current player'
grep -qF 'm->accuracysum += accuracy;' "$CHAL" || fail 'accuracy not averaged from per-human values'
grep -qF 'm.kills * 1000 / m.deaths' "$CHAL" || fail 'KD ratio not graded as a plain decimal ratio'
grep -qF 'm->accuracycount++;' "$CHAL" || fail 'zero-shot humans dropped from the accuracy mean'
# Only real humans grade. The walk skips anything that is not a human slot
# (simulants past the human slots, however staffed) and any open net seat
# (nobody sitting there): either would otherwise enter the accuracy mean
# as a 0% player and halve a two-human match's result.
grep -qF '!mpIsHumanSlotOn(chrnum)' "$CHAL" || fail 'grader does not skip non-human slots'
grep -qF 'netSeatIsOpen(chrnum)' "$CHAL" || fail 'grader does not skip open seats'
if grep -qF 'm.hits * 100 / m.shots' "$CHAL"; then
	fail 'accuracy still pooled from combined shots'
fi
# No 100% caps: one shot can hit several people (penetration, blasts), so a
# calculated accuracy may legitimately read over 100 on the stats screens and
# in the challenge grader.
if grep -qF 'if (accuracy > 1.0f)' "$CHAL"; then
	fail 'challenge accuracy mean capped at 100%'
fi
if grep -qF 'accuracy > 100.0f' "$SRC/game/endscreen.c"; then
	fail 'end-screen accuracy capped at 100%'
fi
if grep -qF 'accuracyfrac > 1.0f' "$MP"; then
	fail 'profile accuracy fraction capped at 1'
fi
# Blast hits count once per victim on the explosion's first frame, never
# against the attacker themselves; chr hits count once per victim per shot
# (penetrating rounds and shotgun pellets included).
grep -qF 'explosionfirstframe' "$SRC/game/chraction.c" || fail 'explosion hits not counted on the first frame'
grep -qF 'aprop != vprop' "$SRC/game/chraction.c" || fail 'self-blast can count as a hit'
grep -qF 'mpstatsRecordChrHit' "$SRC/game/mpstats.c" || fail 'per-victim chr hit recording missing'
grep -qF 'mpstatsRecordChrHit(gset, vprop' "$SRC/game/chraction.c" || fail 'chr hits bypass per-victim recording'
# Explosive throws (mines, grenade, Dragon secondary) count as shots, so their
# delayed blasts have a denominator: hitscan, fired projectile and throw.
[ "$(grep -cF 'mpstatsIncrementPlayerShotCount2(&gset, 0)' "$SRC/game/prop.c")" -ge 3 ] || fail 'explosive throws do not count as shots'
# Penetrating rifles: AM-99, KAR-98 and Moonrailer go through five targets.
for fn in invfunc_am99_single invfunc_am99_scope invfunc_kar98_single invfunc_kar98_scope invfunc_raillaser_charge invfunc_raillaser_usescope; do
	awk "/struct weaponfunc_shootsingle $fn = \{/,/\};/" "$SRC/game/invitems.c" | grep -qF '5, // penetration' || fail "$fn penetration not 5"
done
grep -qF 'CHALBONUS_FINISH_TIME:' "$CHAL" || fail 'finish-time condition missing'
grep -qF 'challengeFinishedWithinTimeLimit' "$CHAL" || fail 'bonus stars not gated on the time limit'
grep -qF 'g_StageTimeElapsed60 < TICKS(g_MpTimeLimit60)' "$CHAL" || fail 'time-limit gate does not mirror lv expiry'
grep -qF 's32 tier = challengeHumanCount() - 1;' "$CHAL" || fail 'thresholds not picked by player count'
grep -qF 'bonus->perfect[tier] > 0' "$CHAL" || fail 'perfect tier not gated on a set threshold'
pass 'grader aggregates team 0 with per-tier goals and thresholds'

# --- marking with simulants --------------------------------------------------
# The mark belongs at the human-count tier. The old blanket return threw away
# the whole mark with more than four humans; per-player bits must also stay
# inside their one byte.
if grep -qF 'PLAYERCOUNT() > MAX_LOCAL_PLAYERS' "$CHAL"; then
	fail 'simulants still discard the whole challenge mark'
fi
grep -qF 'challengeMarkCompleteAtTier(challengeRecordTier(challengeHumanCount())' "$CHAL" || fail 'offline mark does not use the human tier'
grep -qF 'mpindex < MAX_LOCAL_PLAYERS' "$CHAL" || fail 'per-player bits can spill past four players'
grep -qF 'return challengeRecordTier(s_MatchHumans);' "$NS" || fail 'host tier does not use the shared clamp'
grep -qF 'tier = challengeRecordTier(s_End.challengehumans' "$NS" || fail 'client tier does not use the shared clamp'
pass 'simulants never change the record tier or spill into medal bits'

# --- storage and net ---------------------------------------------------------
NETPLUS=$ROOT/port/src/challengeplus.c
grep -qF 'challengeSetMedalIn(g_MpChallengesPlus, i, j + 1, value - 1)' "$NETPLUS" || fail 'stars not read from the star file'
grep -qF 'u32 value = (completion & 1)' "$NETPLUS" || fail 'stars not written to the star file'
grep -qF '(7 << 5)' "$CHAL" || fail 'medal bits not in spare byte bits'
grep -qF '(g_ChallengeMedalLevel & 3) << 2' "$NS" || fail 'medal not packed into MATCH_END'
grep -qF 'challengeSetMedal(s_End.challengeindex, tier' "$NS" || fail 'client does not store host medal'
grep -qF 'NETMSG_MATCH_END' "$NS" || fail 'MATCH_END missing'
pass 'medal bits round-trip through save and MATCH_END'

# --- star tint ---------------------------------------------------------------
grep -q 'mpChallengeStarColour' "$SETUP" || fail 'no star tint helper'
grep -q 'challengeGetMedalBySlot' "$CHAL" || fail 'no slot medal accessor'
grep -qF '0xc0c0c000' "$SETUP" || fail 'silver star colour missing'
grep -qF '0x9a5a1e00' "$SETUP" || fail 'bronze star colour missing'
grep -qF 'menuGetSinOscFrac' "$SETUP" || fail 'perfect star does not shimmer'
pass 'stars tinted bronze/silver/gold/perfect for Plus entries'

# --- end-game panels ---------------------------------------------------------
grep -q 'mpMenuTextChallengeResult' "$INGAME" || fail 'challenge result text missing'
[ "$(count "$INGAME" 'g_MpChallengeResultMenuItems,')" -eq 3 ] || fail 'result line not on all three challenge screens'
grep -q 'g_MpEndscreenExtendedStatsMenuDialog' "$INGAME" || fail 'extended stats panel missing'
[ "$(count "$INGAME" '&g_MpEndscreenExtendedStatsMenuDialog')" -eq 1 ] || fail 'extended stats panel not in end-game chain'
grep -qF '&g_MpEndscreenPlayerStatsMenuDialog' "$INGAME" || fail 'stats panel dropped from the chain'
grep -q 'mpMenuTextExtendedStatValue' "$INGAME" || fail 'extended stats rows missing'
# The success dialog's alternative label colour is checkbox_checked_unfocused,
# which that palette sets to 0x00000000: an alt-colour label on Challenge
# Completed is invisible except mid-swipe while two palettes blend.
if awk '/g_MpChallengeResultMenuItems\[\] = \{/,/MENUITEMTYPE_END/' "$INGAME" | grep -q 'ALTCOLOUR'; then
	fail 'challenge result line uses the transparent success colour'
fi
grep -qF 'MENUITEMFLAG_LABEL_CUSTOMCOLOUR' "$INGAME" || fail 'challenge result line not medal tinted'
# A custom render handler in a dialog row has crashed the port twice (returning
# 0 as the Gfx pointer, and a width read as a lang id), so the panel stays a
# plain column of label rows that the menu lays out itself.
if awk '/g_MpExtendedStatsMenuItems\[\] = \{/,/MENUITEMTYPE_END/' "$INGAME" | grep -q 'CUSTOMRENDER'; then
	fail 'extended stats panel uses a custom renderer'
fi
pass 'challenge result and extended stats panels wired'

# --- kill score --------------------------------------------------------------
# Friendly fire must not earn a medal, but the scenario score cannot stand in:
# objective modes score things other than kills. KILLS grades the kills-only
# score and the end screen offers the same number as a row.
grep -qF 's32 mpstatsGetPlayerKillScore(s32 chrnum)' "$MPSTATS" || fail 'kill score helper missing'
grep -qF 'MPCHR(i)->team == mpchr->team' "$MPSTATS" || fail 'kill score does not discount teammate kills'
grep -qF 'score -= mpchr->killcounts[i]' "$MPSTATS" || fail 'team kills subtract from kill score'
grep -qF 'm->kills += mpstatsGetPlayerKillScore(chrnum)' "$CHAL" || fail 'KILLS bonus does not grade kill score'
grep -qF '"Kill score\n"' "$INGAME" || fail 'kill score row missing from the stats panel'
grep -qF 'EXTSTAT_ROW(14)' "$INGAME" || fail 'kill score row not in the stats menu'
pass 'kill score discounts friendly fire in grading and stats'

# --- scenario rules ----------------------------------------------------------
# A challenge is applied whole: mpApplyConfig copies the stored setup, so
# scenarioInit must run after that copy. Run before it (as it reads above),
# the copy overwrote exactly the scenario's own loadout and options - Dodge
# This would load without One-Hit Kills and Plasma Tag without Fast Movement,
# which only worked in a hand-picked game, where the init ran on the player's
# current setup and their edits came afterwards.
CFG_SNIP=$(awk '/^void mpApplyConfig/,/^}$/' "$MP")
COPY_LINE=$(echo "$CFG_SNIP" | grep -nF 'g_MpSetup = config->config.setup;' | head -1 | cut -d: -f1)
INIT_LINE=$(echo "$CFG_SNIP" | grep -nF 'scenarioInit();' | head -1 | cut -d: -f1)
[ -n "$COPY_LINE" ] && [ -n "$INIT_LINE" ] && [ "$INIT_LINE" -gt "$COPY_LINE" ] \
  || fail 'scenarioInit does not run after the config copy in mpApplyConfig'
grep -qF 'MPOPTION_ONEHITKILLS' "$SRC/game/mplayer/scenarios/dodgethis.inc" || fail 'Dodge This no longer forces one-hit kills'
grep -qF 'MPOPTION_FASTMOVEMENT' "$SRC/game/mplayer/scenarios/plasmaTag.inc" || fail 'Plasma Tag no longer forces fast movement'
pass 'scenario init lands after the stored challenge setup'

# --- melee never counts as shots or hits -------------------------------------
# A punch fires no shot, so a landed melee blow must enter neither side of
# accuracy: chrDamage skips its counting block for melee, and the three
# mpstats counters refuse a melee gset on top of that (object hits and the
# thrown-knife embed path included). The end screen shows the counted
# figures (shots fired, total hits, headshots) from the same counters.
grep -qF 'bool mpstatsGsetIsMelee(struct gset *gset)' "$MPSTATS" || fail 'melee detector missing from mpstats'
grep -qF '(func->type & 0xff) == INVENTORYFUNCTYPE_MELEE' "$MPSTATS" || fail 'melee detector does not test the function type'
[ "$(grep -cF '!mpstatsGsetIsMelee(gset)' "$MPSTATS")" -ge 3 ] || fail 'a shot/hit counter still accepts melee'
grep -qF 'aprop != vprop && !ismelee' "$SRC/game/chraction.c" || fail 'chrDamage still counts melee hits'
grep -qF 's32 mpstatsGetPlayerHitCount(void)' "$MPSTATS" || fail 'total hits helper missing'
# Enemy hits count: gun/hat hits deal no damage but still count - the shot
# connected - so the helper sums head/body/limb/gun/hat. Object hits struck
# a destructible prop, not an enemy, so they stay out. The stock career
# accuracy in mplayer.c reads through the helper rather than re-adding
# regions itself.
grep -qF 'i <= SHOTREGION_HAT' "$MPSTATS" || fail 'total hits does not sum gun/hat regions'
grep -qF 'sum = mpstatsGetPlayerHitCount();' "$MP" || fail 'career accuracy does not use the hit count'
# And the count is gated on the shot having connected: chrDamage takes
# dealtDamage before the shield block (a shield hit still counts - it
# connected and drained armour), so a fully absorbed hit counts but a shot
# that arrived with no damage at all does not. The thrown knife's embed
# path counts the same way (its damage went through chrDamage first).
grep -qF 'bool dealtDamage = damage > 0;' "$SRC/game/chraction.c" || fail 'chrDamage does not capture dealt damage before the shield block'
grep -qF 'aprop != vprop && !ismelee && dealtDamage' "$SRC/game/chraction.c" || fail 'chrDamage counts hits that dealt no damage'
grep -qF '"Shots fired\n"' "$INGAME" || fail 'shots fired row missing from the stats panel'
grep -qF '"Total hits\n"' "$INGAME" || fail 'total hits row missing from the stats panel'
grep -qF '"Headshots\n"' "$INGAME" || fail 'headshots row missing from the stats panel'
grep -qF 'mpstatsGetPlayerHitCount()' "$INGAME" || fail 'stats panel does not read total hits'
pass 'melee excluded from shots and hits, counted figures shown'

# --- kill-streak stats -------------------------------------------------------
# maxsimulkills cannot express these: four kills inside the two second window is
# one largest streak but three multi-kills, and a spree counts a whole life
# rather than a window. All three read fields this build used to leave empty.
grep -qF 'multikillcount += simulkills - 1' "$MPSTATS" || fail 'multi-kills not counted per streak'
grep -qF 'maxkills = g_Vars.currentplayer->killsthislife' "$MPSTATS" || fail 'longest spree not tracked per life'
grep -qF 's32 multikillcount;' "$SRC/include/types.h" || fail 'multi-kill field not named'
grep -qF 'playerstats[i].multikillcount = 0' "$LV" || fail 'multi-kills not reset between matches'
grep -qF 'playerstats[i].maxkills = 0' "$LV" || fail 'spree not reset between matches'
grep -q 'case CHALBONUS_MULTIKILLS' "$CHAL" || fail 'multi-kills not gradable'
grep -q 'case CHALBONUS_LONGEST_SPREE' "$CHAL" || fail 'longest spree not gradable'
grep -qF '"MULTIKILLS"' "$IMPORTER" || fail 'MULTIKILLS tag not in the importer registry'
grep -qF '"LONGEST_SPREE"' "$IMPORTER" || fail 'LONGEST_SPREE tag not in the importer registry'
grep -qF '"Multi-kills\n"' "$INGAME" || fail 'multi-kills row missing from the stats panel'
grep -qF '"Best multi-kill\n"' "$INGAME" || fail 'best-streak row missing from the stats panel'
grep -qF '"Longest spree\n"' "$INGAME" || fail 'longest spree row missing from the stats panel'
grep -qF 'stats->multikillcount' "$INGAME" || fail 'multi-kills row does not read the stat'
grep -qF 'stats->maxkills' "$INGAME" || fail 'longest spree row does not read the stat'
TPLS=("$DOCS"/challenge-[0-9][0-9].md "$DOCS"/challenge+-[0-9][0-9].md "$DOCS"/[0-9]*.\ *.md)
EXISTING=()
for f in "${TPLS[@]}"; do [ -e "$f" ] && EXISTING+=("$f"); done
TPLS=("${EXISTING[@]}")
[ "${#TPLS[@]}" -eq 30 ] || fail "expected 30 challenge templates, found ${#TPLS[@]}"
for f in "${TPLS[@]}"; do
	grep -qF '`MULTIKILLS`' "$f" || fail "$(basename "$f") does not list the MULTIKILLS tag"
	grep -qF '`LONGEST_SPREE`' "$f" || fail "$(basename "$f") does not list the LONGEST_SPREE tag"
done
pass 'streak stats tracked, gradable, shown and listed in all 30 templates'

# --- save layout and star records -------------------------------------------
# The GAME note body is 0xa0 and stock used all but three bits of it, so stars
# go in a per-agent file beside the setups rather than being appended there.
# Save files moved from $S to $V to keep them apart from config and recordings.
GATEFS=$ROOT/port/src/fs.c
GATELIB=$ROOT/port/src/libultra.c
GATEPLUS=$ROOT/port/src/challengeplus.c
GATEGFILE=$SRC/game/gamefile.c
grep -qF 'expStr = saveFilesDir' "$GATEFS" || fail 'no $V placeholder'
grep -q 'fsMoveSaveFilesIntoSubdir' "$GATEFS" || fail 'flat saves are not migrated into saves/'
grep -qF '"$V/" EEPROM_FNAME' "$GATELIB" || fail 'eeprom not in the save-files folder'
grep -qF '"$V/challengeplus.bin"' "$GATEPLUS" || fail 'star file not in the save-files folder'
grep -qF 'challengeplusLoad();' "$GATEGFILE" || fail 'stars not loaded with the agent'
grep -qF 'challengeplusSave();' "$GATEGFILE" || fail 'stars not saved with the agent'
if grep -qF 'savebufferOr(&buffer, challengeGetMedalIn' "$GATEGFILE"; then
	fail 'plus medals still appended to the truncated GAME note'
fi
pass 'save files in their own folder, stars in a per-agent file'

# --- challenge rules: the roll and Akimbo off in challenges ------------------
# A challenge grades a fixed test; a run made with a dodge-roll or a second
# gun is measuring settings rather than play. The forcing keys on the
# challenge lock - the offline Challenge Mode sets it and a challenge room's
# RULES set the same one on the client - so no wire field is needed, and the
# five predicates the moves all route through obey it.
MODOPT=$SRC/game/modoptions.c
MODHDR=$SRC/include/game/modoptions.h
NETRULES=$PORT/src/net/netrules.c
grep -q 'bool modChallengeRulesApply(void)' "$MODOPT" || fail 'no challenge rules predicate'
grep -qF 'bool modChallengeRulesApply(void);' "$MODHDR" || fail 'challenge rules predicate not declared'
grep -qF 'g_BossFile.locktype == MPLOCKTYPE_CHALLENGE' "$MODOPT" || fail 'challenge rules not keyed on the challenge lock'
for fn in modCanPlayerRoll modCanChrRoll modGetSpawnAkimbo modIsAkimboForPlayers modIsAkimboForGuards; do
	awk -v fn="bool $fn(void)" 'index($0, fn){on=1} on{print} on&&/^}/{exit}' "$MODOPT" \
		| grep -q 'modChallengeRulesApply()' || fail "$fn does not obey challenge rules"
done
# The template override: on puts players and sims akimbo in that Plus
# challenge; guards stay forced off either way.
grep -qF 'bool challengePlusAkimboForPlayers(void)' "$CHAL" || fail 'no Plus Akimbo override predicate'
grep -qF 'challengePlusAkimboForPlayers()' "$MODOPT" || fail 'Akimbo predicates do not honour the Plus override'
grep -qF 'u8 g_MpPlusAkimbo[30]' "$CFG" || fail 'per-challenge Akimbo array not generated'
grep -qF 'CHALAKIMBO_PLAYERSANDSIMS' "$ROOT/tools/ci/challengesplus_import.py" || fail 'Akimbo row not in the importer'
awk '/^bool modIsAkimboForGuards\(void\)/{on=1} on{print} on&&/^}/{exit}' "$MODOPT" \
	| grep -q 'challengePlusAkimboForPlayers' && fail 'guards akimbo override leaked in' || true
grep -qF 'challenge rules: roll ' "$CHAL" || fail 'the host does not log the predicates as a challenge starts'
grep -qF 'challenge rules: in force ' "$NETRULES" || fail 'the client does not log the predicates with the rules'
pass 'roll and Akimbo forced off by the challenge lock, logged on both machines'
# Bot names come from 15-byte ROM fields that need not be NUL-terminated (a
# 14-char name plus its newline fills one): copying with strcpy runs into the
# next name and past name[20]. Both copy sites must stay bounded.
if grep -qF 'strcpy(g_BotConfigsArray[i].base.name, config->strings.aibotnames[i])' "$MP"; then
	fail 'ROM bot names copied with unbounded strcpy'
fi
if grep -qF 'strcpy(g_BotConfigsArray[slot].base.name, name)' "$CHAL"; then
	fail 'Plus bot names copied with unbounded strcpy'
fi
grep -qF 'strncpy(g_BotConfigsArray[i].base.name, config->strings.aibotnames[i], 15)' "$MP" || fail 'ROM bot name copy not bounded to the field'
grep -qF "g_BotConfigsArray[i].base.name[15] = '\\0'" "$MP" || fail 'ROM bot name not terminated after bounded copy'
grep -qF 'strncpy(g_BotConfigsArray[slot].base.name, name, 15)' "$CHAL" || fail 'Plus bot name copy not bounded to the field'
pass 'bot names copied bounded from their 15-byte fields'
# The pinned song: template -> track index -> mpChooseTrack override.
grep -qF 's16 g_MpPlusChallengeMusic[30]' "$CFG" || fail 'per-challenge music array not generated'
grep -qF 'challengePlusMusicTrack()' "$MP" || fail 'mpChooseTrack does not consult the challenge song'
grep -qF 'tracknum >= mpGetNumTracks() || !mpIsTrackUnlocked(tracknum)' "$CHAL" || fail 'challenge song has no missing/locked-track fallback'
grep -qF 'TRACK_IDS' "$ROOT/tools/ci/challengesplus_import.py" || fail 'importer does not validate Music against g_MpTracks'
grep -qF 'g_MpPlusChallengeNames[30]' "$CFG" || fail 'per-challenge names array not generated'
grep -qF 'g_MpPlusChallengeMusicFiles[30]' "$CFG" || fail 'per-challenge music files array not generated'
# The file tune is resolved against the live track table (its title is the
# track's port-text name), so no filemusic runtime is needed: a machine
# without that tune misses the row and falls back to its own selection.
grep -qF 'mpGetTrackName(i)' "$CHAL" || fail 'file tune title is not resolved against the track list'

# --- damage-received bonus in weapon units -----------------------------------
# The Damage Received bonus is lower-is-better, and it used to accumulate the
# stored bar fractions through an (s32) per chr - whole deaths, not damage.
# The metric is a float sum now and grades once, x8, in the weapon damage
# units the requirement values are authored in (setup-guide.md).
grep -qF 'f32 damreceived;' "$CHAL" || fail 'the damage-received metric can truncate again'
grep -qF 'value = (s32)(m.damreceived * 8.0f + 0.5f);' "$CHAL" || fail 'the damage-received bonus is not graded in weapon units'
pass 'damage-received grades in weapon-damage units, rounded once'

# --- Attrition scenario --------------------------------------------------------
# The shared-pool team mode: scenario id, respawn gate beside One Shall
# Stand...'s, and the per-challenge pool authored by the Lives row.
grep -qF '#define MPSCENARIO_ATTRITION' "$ROOT/src/include/constants.h" || fail 'attrition scenario id missing'
grep -qF 'attritionLivesSpent' "$ROOT/src/game/player.c" || fail 'attrition respawn gate missing from player.c'
grep -qF 'attritionMatchOver' "$ROOT/src/game/lv.c" || fail 'attrition end condition missing from lv.c'
grep -qF 'u8 g_MpPlusChallengeLives[30][4]' "$CFG" || fail 'per-challenge lives array not generated'
grep -qF 'g_MpPlusChallengeLives' "$ROOT/src/game/mplayer/scenarios/attrition.inc" || fail 'attrition init does not read the authored pool'
grep -qF 'g_MpSetup.options |= MPOPTION_TEAMSENABLED' "$ROOT/src/game/mplayer/scenarios/attrition.inc" || fail 'attrition does not force teams on'
grep -qF 'attritionSeatDead' "$ROOT/src/game/mplayer/scenarios/attrition.inc" || fail 'attrition human-death detection missing'
grep -qF 'MPSCENARIO_ATTRITION && attritionLivesSpent' "$ROOT/port/src/net/netspec.c" || fail 'attrition spectate wiring missing from netspec.c'
pass 'attrition scenario wired (pool, respawn gate, challenge lives, spectate)'

grep -qF 'g_MpPlusChallengeGunGameLadders' "$ROOT/src/game/mplayer/scenarios/gungame.inc" || fail 'gungame init does not read the authored ladder'
grep -qF 'mpGunGameLaddersFind' "$ROOT/src/game/mplayer/scenarios/gungame.inc" || fail 'gungame does not resolve the authored ladder by name'
pass 'gun game scenario wired (ladder row resolved from the ladders list)'

grep -qF 'CHALBONUS_AVG_LONGEST_SPREE' "$ROOT/src/game/challenge.c" || fail 'avg longest spree is not graded'
grep -qF 'spreecount' "$ROOT/src/game/challenge.c" || fail 'avg longest spree has no mean denominator'
pass 'avg longest spree wired (mean of the humans best lives, x1000)'

echo "challengesplusmedals: all gates passed"
