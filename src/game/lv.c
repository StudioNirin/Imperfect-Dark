#ifndef PLATFORM_N64
#include "headfit.h"
#include "trace.h"
#include "statehash.h"
#include "net/net.h"
#else
#define NET_REMOTE_PASS_BEGIN()
#define NET_REMOTE_PASS_END()
#endif
#include <ultra64.h>
#include "constants.h"
#ifndef PLATFORM_N64
#include "modsegs.h"
#endif
#include "bss.h"
#include "data.h"
#include "game/activemenu.h"
#include "game/atan2f.h"
#include "game/bg.h"
#include "game/body.h"
#include "game/bondgun.h"
#include "game/bondhead.h"
#include "game/bondmove.h"
#include "game/coop.h"
#include "game/bondview.h"
#include "game/bondwalk.h"
#include "game/camdraw.h"
#include "game/casing.h"
#include "game/cheats.h"
#include "game/chr.h"
#include "game/chraction.h"
#include "game/credits.h"
#include "game/debug.h"
#include "game/dlights.h"
#include "game/explosions.h"
#include "game/filemgr.h"
#include "game/game_006900.h"
#include "game/game_00b820.h"
#include "game/gunfx.h"
#include "game/game_0b0fd0.h"
#include "game/modelmgr.h"
#include "game/portal.h"
#include "game/fmb.h"
#include "game/sky.h"
#include "game/artifact.h"
#include "game/game_1531a0.h"
#include "game/zbuf.h"
#include "game/challenge.h"
#include "game/chrmgr.h"
#include "game/env.h"
#include "game/gfxmemory.h"
#include "game/gunfx.h"
#include "game/hudmsg.h"
#include "game/inv.h"
#include "game/lang.h"
#include "game/lv.h"
#include "game/menu.h"
#include "game/mainmenu.h"
#include "game/modoptions.h"
#include "game/mplayer/mplayer.h"
#include "game/mpstats.h"
#include "game/mplayer/scenarios.h"
#include "game/mplayer/setup.h"
#include "game/music.h"
#include "game/nbomb.h"
#include "game/objectives.h"
#include "game/pak.h"
#include "game/pdmode.h"
#include "game/player.h"
#include "game/playermgr.h"
#include "game/playerreset.h"
#include "game/prop.h"
#include "game/propobj.h"
#include "game/propobjstop.h"
#include "game/propsnd.h"
#include "game/room.h"
#include "game/savebuffer.h"
#include "game/setup.h"
#include "game/shards.h"
#include "game/sky.h"
#include "game/smoke.h"
#include "game/sparks.h"
#include "game/splat.h"
#include "game/spartanshield.h"
#include "game/stars.h"
#include "game/stubs/game_013540.h"
#include "game/stubs/game_015260.h"
#include "game/stubs/game_015270.h"
#include "game/stubs/game_0153f0.h"
#include "game/stubs/game_015400.h"
#include "game/stubs/game_015410.h"
#include "game/tex.h"
#include "game/texdecompress.h"
#include "game/tiles.h"
#include "game/title.h"
#include "game/training.h"
#include "game/utils.h"
#include "game/vtxstore.h"
#include "game/wallhit.h"
#include "game/weather.h"
#include "screenshot.h"
#include "lib/anim.h"
#include "lib/args.h"
#include "lib/collision.h"
#include "lib/crash.h"
#include "lib/joy.h"
#include "lib/lib_06440.h"
#include "lib/lib_317f0.h"
#include "lib/main.h"
#include "lib/model.h"
#include "lib/mtx.h"
#include "lib/music.h"
#include "lib/rng.h"
#include "lib/sched.h"
#include "lib/snd.h"
#include "lib/vars.h"
#include "lib/vi.h"
#include "types.h"
#ifndef PLATFORM_N64
#include "gexplus.h"
#include "gemusic.h"
#include "gecinema.h"
#include "gecredits.h"
#include "gexfront.h"
#include "gegadgets.h"
#include "modloader.h"
#endif
#ifndef PLATFORM_N64
#include "mod.h"
#include "video.h"
#include "record.h"
#include "xblamesh.h"
#include "xblastage.h"
#include "gebeanstage.h"
#include "gewater.h"
#include "game/modrules.h"
#include "game/modrun.h"
#include <stdlib.h>
#include "system.h"
#ifndef PLATFORM_N64
#include "getank.h"
#include "sitchair.h"
#include "simnav.h"
#include "getexsurface.h"
#include "geimpact.h"
#include "gehitpuff.h"
#include "game/camera.h"
#include "gbiex.h"
#include "hdpreload.h"
#include "killfeed.h"
#endif

extern s32 g_ExitFrame;
extern s32 g_AlarmAtFrame;
extern s32 g_ShotFrame;
extern s32 g_PoseAnims[]; // --test-anim ID[,ID...] (lvTestAnimTick)
extern s32 g_PoseFrame;
extern s32 g_PoseFrames[];
extern s32 g_NumPoseFrames;
extern f32 g_PoseSpeeds[];
extern s32 g_NumPoseSpeeds;
extern f32 g_PoseSpeed;
extern s32 g_PoseAtFrame;
extern s32 g_PoseEach;
extern f32 g_PoseFace;
extern s32 g_PosePlay;
extern s32 g_PosePush;
extern s32 g_TestDodge;
extern s32 g_TestSprint;
extern s32 g_NumPoseAnims;
#endif

struct sndstate *g_MiscSfxAudioHandles[3];
u32 var800aa5bc;
s32 g_MiscSfxActiveTypes[3];

u32 var80084010 = 0;
bool var80084014 = false;
f32 var80084018 = 1;
u32 var8008401c = 0x00000001;

s32 g_Difficulty = DIFF_A;

s32 g_StageTimeElapsed60 = 0;
s32 g_MpTimeLimit60 = SECSTOTIME60(60 * 10); // 10 minutes
s32 g_MpScoreLimit = 10;
s32 g_MpTeamScoreLimit = 20;
struct sndstate *g_MiscAudioHandle = NULL;
s32 g_NumReasonsToEndMpMatch = 0;
s32 g_MpEndMatchDelay60 = 0;
f32 g_StageTimeElapsed1f = 0;
bool var80084040 = true;

u32 g_MiscSfxSounds[] = {
	SFX_HEARTBEAT,
	SFX_SLAYER_WHIR,
	SFX_SLAYER_BEEP,
};

s32 var80084050 = 0;

s16 g_FadeNumFrames = 0;
f32 g_FadeFrac = -1;
u32 g_FadePrevColour = 0;
u32 g_FadeColour = 0;
s16 g_FadeDelay = 0;

u32 getVar80084040(void)
{
	return var80084040;
}

void setVar80084040(u32 value)
{
	var80084040 = value;
}

void lvInit(void)
{
	g_Vars.lockscreen = 0;
	g_Vars.joydisableframestogo = -1;
}

void lvResetMiscSfx(void)
{
	s32 i;

	for (i = 0; i != ARRAYCOUNT(g_MiscSfxAudioHandles); i++) {
		g_MiscSfxAudioHandles[i] = NULL;
		g_MiscSfxActiveTypes[i] = -1;
	}
}

s32 lvGetMiscSfxIndex(u32 type)
{
	s32 i;

	for (i = 0; i != ARRAYCOUNT(g_MiscSfxActiveTypes); i++) {
		if (g_MiscSfxActiveTypes[i] == type) {
			return i;
		}
	}

	return -1;
}

void lvSetMiscSfxState(u32 type, bool play)
{
	if (play) {
		if (lvGetMiscSfxIndex(type) == -1) {
			s32 index = lvGetMiscSfxIndex(-1);

#if VERSION >= VERSION_NTSC_1_0
			if (index != -1 && g_MiscSfxAudioHandles[index] == NULL)
#else
			if (index != -1)
#endif
			{
				sndStart(var80095200, g_MiscSfxSounds[type], &g_MiscSfxAudioHandles[index], -1, -1, -1, -1, -1);
				g_MiscSfxActiveTypes[index] = type;
			}
		}
	} else {
		u32 stack;
		s32 index = lvGetMiscSfxIndex(type);

		if (index != -1) {
			audioStop(g_MiscSfxAudioHandles[index]);
#if VERSION < VERSION_NTSC_1_0
			g_MiscSfxAudioHandles[index] = 0;
#endif
			g_MiscSfxActiveTypes[index] = -1;
		}
	}
}

void lvUpdateMiscSfx(void)
{
	s32 i;

	if (g_Vars.lvupdate240 == 0) {
		for (i = 0; i != ARRAYCOUNT(g_MiscSfxActiveTypes); i++) {
			lvSetMiscSfxState(i, false);
		}
	} else {
		bool usingboost = g_Vars.speedpillon
			&& lvGetSlowMotionType() == SLOWMOTION_OFF
			&& g_Vars.in_cutscene == false;
		bool usingrocket;

		lvSetMiscSfxState(MISCSFX_BOOSTHEARTBEAT, usingboost);

		usingrocket = false;

		for (i = 0; i < PLAYERCOUNT(); i++) {
			if (g_Vars.players[i]->visionmode == VISIONMODE_SLAYERROCKET) {
				usingrocket = true;
			}
		}

		lvSetMiscSfxState(MISCSFX_SLAYERROCKETHUM, usingrocket);
		lvSetMiscSfxState(MISCSFX_SLAYERROCKETBEEP, usingrocket);
	}

	if (g_Vars.lvupdate240 == 0 && g_MiscAudioHandle && sndGetState(g_MiscAudioHandle) != AL_STOPPED) {
		audioStop(g_MiscAudioHandle);
	}
}

void lvReset(s32 stagenum)
{
#ifndef PLATFORM_N64
	// --mod-segs-enter: a mod's segments swapped in where the live mode will
	// (modsegs.h); nothing unless the switch is given
	modSegsTestHook(stagenum);

	// Head measurements and offsets are the last stage's files and copies
	headfitReset();
#endif

	lvFadeReset();

	var80084014 = false;
	var80084010 = 0;

#if VERSION >= VERSION_NTSC_1_0
	joyLockCyclicPolling();

	g_Vars.joydisableframestogo = 10;
#else
	if (joyIsCyclicPollingEnabled()) {
		joyDisableCyclicPolling(760, "lv.c");

		g_Vars.joydisableframestogo = 10;
	}
#endif

	g_Vars.paksneededforgame = 0;
	g_Vars.paksneededformenu = 0;
	g_Vars.stagenum = stagenum;

	cheatsReset();

	var80084040 = true;
	g_Vars.lvframenum = 0;
	var80084050 = 0;

	g_Vars.lvframe60 = 0;
	g_Vars.lvupdate240 = 4;

#if VERSION >= VERSION_NTSC_1_0
	g_Vars.lvupdate60f = 1.0f;
	g_Vars.lvupdate60frealprev = PALUPF(1);
#else
	g_Vars.lvupdate60frealprev = PALUPF(1);
	g_Vars.lvupdate60f = 1.0f;
#endif

	g_Vars.lvupdate60freal = g_Vars.lvupdate60frealprev;

	g_StageTimeElapsed60 = 0;
	g_StageTimeElapsed1f = 0;

	g_Vars.speedpilltime = 0;
	g_Vars.speedpillchange = 0;
	g_Vars.speedpillwant = 0;
	g_Vars.speedpillon = false;

	g_Vars.restartlevel = false;
	g_Vars.aibuddiesspawned = false;
	g_Vars.totalkills = 0;
	g_Vars.antiheadnum = -1;
	g_Vars.antibodynum = -1;
#ifndef PLATFORM_N64
	coopAntiResetBodies();
#endif
	g_Vars.dontplaynrg = false;
	g_Vars.in_cutscene = false;
	g_Vars.autocutplaying = false;
	g_Vars.autocutfinished = false;
	g_Vars.autocutgroupskip = false;

	g_MiscAudioHandle = NULL;

	musicReset();
	modelmgrSetLvResetting(true);
	surfaceReset();
	texReset();

#ifndef PLATFORM_N64
	// The XBLA meshes hold their registry by modeldef and modelnode address,
	// and every one of those belonged to the pool texReset() has just rebuilt
	xblaMeshResetModels();

	// And the release's level file, if the last stage drew one: the next
	// decides for itself, under whatever the switches say now
	xblaStageLevelReset();

	// what a shot does to a converted GoldenEye level's images is GoldenEye's
	geTexSurfaceReset(stagenum);

	// online, GoldenEye's folder can still be loaded as a stage loads under it
	// (a campaign host's): its model and textures were in the pools just reset
	if (g_NetMode != NETMODE_NONE) {
		gexFrontStageReset();
	}
	geImpactStageStart(stagenum);
	geHitPuffStageStart(stagenum);
	traceNoteEvent("stage 0x%02x loading", stagenum);
#endif

	textReset();
	hudmsgsReset();

	if (stagenum == STAGE_TEST_OLD) {
		titleReset();
	}

	if (stagenum == STAGE_TITLE) {
		titleReset();
	} else if (stagenum == STAGE_BOOTPAKMENU) {
		// empty
	} else if (stagenum == STAGE_CREDITS) {
		// empty
	} else if (stagenum == STAGE_4MBMENU) {
		// empty
	} else {
		s32 i;
		s32 j;

		tilesReset();
		bgReset(g_Vars.stagenum);
		bgBuildTables(g_Vars.stagenum);
		skyReset(g_Vars.stagenum);

#ifndef PLATFORM_N64
		geTankReset();
		sitChairReset();
		simnavStageStart(stagenum); // Mod.SimNavDebug or Mod.SimBrain=modern only
#endif

#ifndef PLATFORM_N64
		// a mission of Perfect Dark's starts its music from its intro's list
		// (aiPlayDefaultTracks); GoldenEye starts a level's as the level
		// starts, and its missions' lists have no such command; nor has an
		// arena a Randomizer run lands on (modRunStageStartsMusic())
		if (g_Vars.normmplayerisrunning || geMusicIsStage(stagenum) || modRunStageStartsMusic(stagenum)) {
#else
		if (g_Vars.normmplayerisrunning) {
#endif
			musicSetStageAndStartMusic(stagenum);
		} else {
			musicSetStage(stagenum);
		}

		if (g_Vars.normmplayerisrunning) {
			mpApplyLimits();
		}

		if (g_Vars.mplayerisrunning == false) {
			g_Vars.playerstats[0].mpindex = MPINDEX_SOLO;
			g_PlayerConfigsArray[MPINDEX_SOLO].contpad1 = 0;
			g_PlayerConfigsArray[MPINDEX_SOLO].contpad2 = 1;
		}

		for (i = 0; i != ARRAYCOUNT(g_Vars.playerstats); i++) {
			g_Vars.playerstats[i].damagescale = 1;
			g_Vars.playerstats[i].drawplayercount = 0;
			g_Vars.playerstats[i].distance = 0;
			g_Vars.playerstats[i].backshotcount = 0;
			g_Vars.playerstats[i].armourcount = 0;
			g_Vars.playerstats[i].fastest2kills = S32_MAX;
			g_Vars.playerstats[i].slowest2kills = 0;
			g_Vars.playerstats[i].maxkills = 0;
			g_Vars.playerstats[i].maxsimulkills = 0;
			g_Vars.playerstats[i].multikillcount = 0;
			g_Vars.playerstats[i].longestlife = 0;
			g_Vars.playerstats[i].shortestlife = S32_MAX;
			g_Vars.playerstats[i].tokenheldtime = 0;
			g_Vars.playerstats[i].damreceived = 0;
			g_Vars.playerstats[i].damtransmitted = 0;
			g_Vars.playerstats[i].assists = 0;

			for (j = 0; j != ARRAYCOUNT(g_Vars.playerstats[i].kills); j++) {
				g_Vars.playerstats[i].kills[j] = 0;
			}
		}

		mpstatsResetAssists();
	}

	mpSetDefaultNamesIfEmpty();
	animsReset();
	objectivesReset();
	vtxstoreReset();
	modelmgrReset();
	psReset();
#ifndef PLATFORM_N64
	// netplay: the match's seeds, the same point on every machine (H4)
	if (g_NetMode != NETMODE_NONE) netStageSeed();
	// A GoldenEye stage's HD meshes are built as its models load, not on
	// their first frame on screen (hdpreload.c)
	hdPreloadBegin(stagenum);
#endif
	setupLoadFiles(stagenum);
	scenarioReset();
	varsReset();
	propsReset();
	chrmgrReset();
	bodiesReset(stagenum);
	setupCreateProps(stagenum);
	tagsReset();
	explosionsReset();
	smokeReset();
	sparksReset();
	weatherReset();
	lvResetMiscSfx();

#ifndef PLATFORM_N64
	// The stages with a star field, as the mod's scene code has them - the
	// list bgRenderScene() draws for - and nothing left over from the last
	// stage for the others
	starsClear();

	if (g_Vars.stagenum == modDataBgStage(STAGE_ESCAPE)
			|| g_Vars.stagenum == modDataBgStage(STAGE_EXTRACTION)
			|| g_Vars.stagenum == modDataBgStage(STAGE_INFILTRATION)
			|| g_Vars.stagenum == modDataBgStage(STAGE_DEFECTION)
			|| g_Vars.stagenum == modDataBgStage(STAGE_ATTACKSHIP)
			|| g_Vars.stagenum == modDataBgStage(STAGE_TEST_OLD)
			|| modRunWantsStars(g_Vars.stagenum)) {
		starsReset();
	}
#else
	switch (g_Vars.stagenum) {
	case STAGE_ESCAPE:
	case STAGE_EXTRACTION:
	case STAGE_INFILTRATION:
	case STAGE_DEFECTION:
	case STAGE_ATTACKSHIP:
	case STAGE_TEST_OLD:
		starsReset();
		break;
	}
#endif

	func0f0099a4();
	boltbeamsReset();
	lasersightsReset();
	stub0f013540();
	shardsReset();
	frReset();

	if (g_Vars.stagenum == STAGE_TITLE) {
		// empty
	} else if (stagenum == STAGE_BOOTPAKMENU) {
		setCurrentPlayerNum(0);
		menuReset();
	} else if (stagenum == STAGE_4MBMENU) {
		setCurrentPlayerNum(0);
		menuReset();
	} else if (stagenum == STAGE_CREDITS) {
		creditsReset();
	} else {
		s32 i;

		utilsReset();
		casingsReset();

		for (i = 0; i < PLAYERCOUNT(); i++) {
			setCurrentPlayerNum(i);
			g_Vars.currentplayer->usedowntime = 0;
			g_Vars.currentplayer->invdowntime = g_Vars.currentplayer->usedowntime;

			menuReset();
			amReset();
			invReset();
			bgunReset();
			playerLoadDefaults();
			playerReset();
			playerSpawn();
			bheadReset();

			if (g_Vars.normmplayerisrunning && (g_MpSetup.options & MPOPTION_TEAMSENABLED)) {
				playermgrCalculateAiBuddyNums();
			}
		}

		acousticReset();
		portalsReset();
		lightsReset();
		setCurrentPlayerNum(0);
	}

	if (g_Vars.lvmpbotlevel) {
		mpCalculateTeamIsOnlyAi();
	}

	paksReset();
	sndResetCurMp3();

	if (stagenum == STAGE_BOOTPAKMENU) {
		bootmenuReset();
	}

	if (stagenum == STAGE_4MBMENU) {
		fmbReset();
	}

	if (IS8MB()) {
		pheadReset();
	}

#ifndef PLATFORM_N64
	// and the first-person guns the stage has handed out
	hdPreloadEnd();
#endif

	modelmgrSetLvResetting(false);
	var80084018 = 1;
	schedResetArtifacts();
#ifndef PLATFORM_N64
	// And empty them: the list drawn on the new stage's first frames is the
	// one the last stage wrote, whose glares point at that stage's lights; a
	// Randomizer run's hop, a level straight to a level, read one as an
	// index into this stage's light table (crash 20260928-130257).
	schedInitArtifacts();
#endif
	lvSetPaused(0);

#if PIRACYCHECKS
	{
		u32 checksum = 0;
		s32 *i = (s32 *)&lvGetSlowMotionType;
		s32 *end = (s32 *)&lvTick;

		while (i < end) {
			checksum += *i;
			i++;
		}

		if (checksum != CHECKSUM_PLACEHOLDER) {
			// This is writing a file to the start of the EEPROM data.
			// The file is PAKFILETYPE_TERMINATOR, which is used internally to
			// mark the end of the usable space. This effectively deletes all
			// save data on the game pak and makes it permanently unusable.
			u32 address = 0;
			u32 buffer[4];
			buffer[0] = 0xbb8b80bd;
			buffer[1] = 0xffffffff;
			buffer[2] = 0x020f0100;
			buffer[3] = 0xcd31100b;
			osEepromLongWrite(&g_PiMesgQueue, address, (u8 *)&buffer, 0x10);
			g_Paks[SAVEDEVICE_GAMEPAK].headercachecount = 0;
		}
	}
#endif

}

void lvConfigureFade(u32 color, s16 num_frames)
{
	g_FadeNumFrames = num_frames;
	g_FadePrevColour = g_FadeColour;

	if (g_FadeNumFrames == 0) {
		g_FadeColour = color;
		g_FadeFrac = -1;
		return;
	}

	g_FadeFrac = 0;
	g_FadeColour = color;
	g_FadeDelay = 2;
}

#ifndef PLATFORM_N64
/**
 * TAA's brackets round the current player's world (gSPTaaEXT). The camera
 * matrix the rooms are drawn through works in draw space - the world less
 * globaldrawworldoffset, times scale_bg2gfx - and the offset moves with the
 * camera's room, so the renderer is handed world -> clip with both folded in:
 * then last frame's and this frame's compare whatever room either was in.
 */
static Gfx *lvRenderTaa(Gfx *gdl, bool begin)
{
	f32 *m = NULL;

	if (begin && camGetMtxF006c()) {
		Mtxf *vp = camGetMtxF006c();
		f32 s = g_Vars.currentplayerstats->scale_bg2gfx;
		struct coord *off = &g_Vars.currentplayer->globaldrawworldoffset;
		s32 j;

		m = gfxAllocateMatrix();

		// v * T(-off) * S * vp: rows 0-2 scale vp's, row 3 is vp's own
		// translation less the offset's share
		for (j = 0; j < 4; j++) {
			m[0 * 4 + j] = s * vp->m[0][j];
			m[1 * 4 + j] = s * vp->m[1][j];
			m[2 * 4 + j] = s * vp->m[2][j];
			m[3 * 4 + j] = vp->m[3][j] - s * (off->x * vp->m[0][j] + off->y * vp->m[1][j] + off->z * vp->m[2][j]);
		}
	}

	gSPTaaEXT(gdl++, begin && m != NULL, g_Vars.currentplayernum, m);

	return gdl;
}
#endif

Gfx *lvRenderFade(Gfx *gdl)
{
	u32 colour = g_FadeColour;
	u32 inset = 0;

	if (g_Vars.stagenum == STAGE_TEST_OLD) {
		inset = 61;
	}

	if (g_FadeFrac >= 0) {
		if (g_FadeDelay > 0) {
			g_FadeDelay--;
		} else {
#if VERSION >= VERSION_PAL_BETA
			g_FadeFrac += g_Vars.diffframe60freal / g_FadeNumFrames;
#else
			g_FadeFrac += g_Vars.diffframe60f / g_FadeNumFrames;
#endif

			if (g_FadeFrac >= 1) {
				g_FadeFrac = -1;
			}
		}
	}

	if (g_FadeFrac < 0) {
		if ((g_FadeColour & 0xff) == 0) {
			return gdl;
		}
	} else {
		colour = colourBlend(g_FadeColour, g_FadePrevColour, g_FadeFrac * 255);
	}

	if ((colour & 0xff) == 0) {
		return gdl;
	}

	gDPPipeSync(gdl++);
	gDPSetRenderMode(gdl++, G_RM_CLD_SURF, G_RM_CLD_SURF2);
	gDPSetCombineMode(gdl++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
	gDPSetPrimColorViaWord(gdl++, 0, 0, colour);

	gDPFillRectangle(gdl++,
			viGetViewLeft(),
			viGetViewTop() + inset,
			viGetViewLeft() + viGetViewWidth() + 1,
			viGetViewTop() + viGetViewHeight() - inset + 2);

	return text0f153838(gdl);
}

bool lvIsFadeActive(void)
{
	return g_FadeFrac >= 0;
}

void lvFadeReset(void)
{
	g_FadeNumFrames = 0;
	g_FadeFrac = -1;
	g_FadePrevColour = 0;
	g_FadeColour = 0;
	g_FadeDelay = 0;
}

bool lvUpdateTrackedProp(struct trackedprop *trackedprop, s32 index)
{
	f32 y1;
	f32 x1;
	f32 y2;
	f32 x2;
	struct prop *prop = trackedprop->prop;
	struct chrdata *chr;

	if (trackedprop->prop && prop->chr) {
		switch (trackedprop->prop->type) {
		case PROPTYPE_PLAYER:
			if (playermgrGetPlayerNumByProp(prop) == g_Vars.currentplayernum) {
				return false;
			}
			// fall through
		case PROPTYPE_CHR:
			chr = trackedprop->prop->chr;

			if (chrIsDead(trackedprop->prop->chr)) {
				if (index >= 0) {
					// Existing trackedprop
					if (g_Vars.currentplayer->targetset[index] < TICKS(129)) {
						g_Vars.currentplayer->targetset[index] = TICKS(129);
					}

					if (g_Vars.currentplayer->targetset[index] >= (PAL ? 146 : 175)) {
						trackedprop->prop = NULL;
						return false;
					}
				} else {
					// lookingatprop
					trackedprop->prop = NULL;
					return false;
				}
			}

			if ((trackedprop->prop->flags & PROPFLAG_ONTHISSCREENTHISTICK)
					&& (chr->chrflags & CHRCFLAG_NOAUTOAIM) == 0) {
				struct model *model = chr->model;
				x1 = -1;
				y1 = -1;
				x2 = -2;
				y2 = -2;

				if (modelGetScreenCoords(model, &x2, &x1, &y2, &y1)) {
					break;
				}
				return false;
			}
			return false;
		case PROPTYPE_OBJ:
		case PROPTYPE_WEAPON:
			if (trackedprop->prop->flags & PROPFLAG_ONTHISSCREENTHISTICK) {
				struct defaultobj *obj = trackedprop->prop->obj;
				struct model *model = obj->model;
				x1 = -1;
				y1 = -1;
				x2 = -2;
				y2 = -2;

				if (modelGetScreenCoords(model, &x2, &x1, &y2, &y1)) {
					break;
				}
				return false;
			}
			return false;
		case PROPTYPE_DOOR:
		case PROPTYPE_EYESPY:
		case PROPTYPE_EXPLOSION:
		case PROPTYPE_SMOKE:
		default:
			return false;
		}

		trackedprop->x1 = x1 - 2;
		trackedprop->x2 = x2 + 2;
		trackedprop->y1 = y1 - 2;
		trackedprop->y2 = y2 + 2;
	}

	return true;
}

#ifdef DEBUG
Gfx *lvRenderManPosIfEnabled(Gfx *gdl)
{
	char bufroom[16];
	char bufx[16];
	char bufy[16];
	char bufz[16];
	char bufdir[16];
	s32 x;
	s32 y;
	s32 y2;

	if (debugIsManPosEnabled()) {
		f32 xfrac = g_Vars.currentplayer->bond2.unk00.x;
		f32 zfrac = g_Vars.currentplayer->bond2.unk00.z;

		char directions[][3] = {
			{'n', '\0', '\0'},
			{'n', 'e',  '\0'},
			{'e', '\0', '\0'},
			{'s', 'e',  '\0'},
			{'s', '\0', '\0'},
			{'s', 'w',  '\0'},
			{'w', '\0', '\0'},
			{'n', 'w',  '\0'},
			{'n', '\0', '\0'},
		};

		s32 degrees = atan2f(-xfrac, zfrac) * 180.0f / M_PI;

		sprintf(bufroom, "R=%d(%d)", g_Vars.currentplayer->prop->rooms[0], g_Vars.currentplayer->cam_room);
		sprintf(bufx, "%s%sx %4.0f", "", "", g_Vars.currentplayer->prop->pos.x);
		sprintf(bufy, "%s%sy %4.0f", "", "", g_Vars.currentplayer->prop->pos.y);
		sprintf(bufz, "%s%sz %4.0f", "", "", g_Vars.currentplayer->prop->pos.z);
		sprintf(bufdir, "%s %3d", &directions[(degrees + 22) / 45], degrees);

		x = viGetViewLeft() + 17;
		y = viGetViewTop() + 17;
		y2 = y + 10;
		gdl = text0f153628(gdl);
		gdl = text0f153a34(gdl, 0, y - 1, viGetWidth(), y2 + 1, 0x00000064);

		gdl = textRenderProjected(gdl, &x, &y, bufroom, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0xffffffff, viGetWidth(), viGetHeight(), 0, 0);

		x = viGetViewLeft() + 87;
		gdl = textRenderProjected(gdl, &x, &y, bufx, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0xffffffff, viGetWidth(), viGetHeight(), 0, 0);

		x = viGetViewLeft() + 141;
		gdl = textRenderProjected(gdl, &x, &y, bufy, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0xffffffff, viGetWidth(), viGetHeight(), 0, 0);

		x = viGetViewLeft() + 195;
		gdl = textRenderProjected(gdl, &x, &y, bufz, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0xffffffff, viGetWidth(), viGetHeight(), 0, 0);

		x = viGetViewLeft() + 249;
		gdl = textRenderProjected(gdl, &x, &y, bufdir, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0xffffffff, viGetWidth(), viGetHeight(), 0, 0);

		gdl = text0f153780(gdl);
	}

	return gdl;
}
#endif

void lvFindThreatsForProp(struct prop *prop, bool inchild, struct coord *playerpos, bool *activeslots, f32 *distances)
{
	bool condition = true;
	struct defaultobj *obj;
	bool pass;
	f32 sp88;
	f32 sp84;
	f32 sp80;
	f32 sp76;
	s32 i;
	struct model *model;
	struct weaponobj *weapon;

	if (!inchild && prop->z < 0) {
		condition = false;
	}

	if (prop->obj
			&& (prop->flags & PROPFLAG_ONTHISSCREENTHISTICK)
			&& (prop->type == PROPTYPE_OBJ || prop->type == PROPTYPE_WEAPON)
			&& condition) {
		pass = false;
		obj = prop->obj;
		model = prop->obj->model;

		if (obj
				&& obj->type == OBJTYPE_AUTOGUN
				&& (obj->flags2 & (OBJFLAG2_AUTOGUN_MALFUNCTIONING1 | OBJFLAG2_AICANNOTUSE)) == 0) {
			pass = true;
		}

		if (obj && obj->modelnum == MODEL_SK_SHUTTLE) {
			pass = true;
		}

		weapon = (struct weaponobj *)prop->obj;

		if (weapon && prop->obj->type == OBJTYPE_WEAPON) {
			switch (weaponHost(weapon->weaponnum)) {
			case WEAPON_GRENADE:
			case WEAPON_NBOMB:
			case WEAPON_TIMEDMINE:
			case WEAPON_PROXIMITYMINE:
			case WEAPON_REMOTEMINE:
				pass = true;
				break;
			case WEAPON_DRAGON:
				if (weapon->gunfunc == (u32)FUNC_SECONDARY) {
					pass = true;
				}
				break;
			}
		}

		if (obj->modelnum == MODEL_TARGET && frIsTargetOneHitExplodable(prop)) {
			pass = true;
		}

		if (pass) {
			for (i = 0; i < ARRAYCOUNT(g_Vars.currentplayer->trackedprops); i++) {
				if (g_Vars.currentplayer->trackedprops[i].prop == prop) {
					pass = false;
				}
			}
		}

		if (pass) {
			sp84 = -1;
			sp88 = -1;
			sp76 = -2;
			sp80 = -2;

			if (!modelGetScreenCoords(model, &sp76, &sp84, &sp80, &sp88)) {
				pass = false;
			}
		}

		if (pass) {
			f32 furtherestdist = 0;
			s32 index = -1;

			f32 sqdist =
				(prop->pos.f[0] - playerpos->f[0]) * (prop->pos.f[0] - playerpos->f[0]) +
				(prop->pos.f[1] - playerpos->f[1]) * (prop->pos.f[1] - playerpos->f[1]) +
				(prop->pos.f[2] - playerpos->f[2]) * (prop->pos.f[2] - playerpos->f[2]);

			for (i = 0; i < ARRAYCOUNT(g_Vars.currentplayer->trackedprops); i++) {
				if (!activeslots[i]) {
					index = i;
				}
			}

			if (index == -1) {
				// No slots available - consider replacing the furtherest
				for (i = 0; i < ARRAYCOUNT(g_Vars.currentplayer->trackedprops); i++) {
					if (distances[i] > furtherestdist) {
						furtherestdist = distances[i];
						index = i;
					}
				}

				if (sqdist >= furtherestdist) {
					index = -1;
				}
			}

			if (index >= 0) {
				g_Vars.currentplayer->trackedprops[index].prop = prop;
				g_Vars.currentplayer->trackedprops[index].x1 = sp84 - 2;
				g_Vars.currentplayer->trackedprops[index].x2 = sp76 + 2;
				g_Vars.currentplayer->trackedprops[index].y1 = sp88 - 2;
				g_Vars.currentplayer->trackedprops[index].y2 = sp80 + 2;
				g_Vars.currentplayer->targetset[index] = 0;
				activeslots[index] = true;
				distances[index] = sqdist;
			}
		}
	}

	if (prop->child) {
		lvFindThreatsForProp(prop->child, true, playerpos, activeslots, distances);
	}

	if (inchild && prop->next) {
		lvFindThreatsForProp(prop->next, inchild, playerpos, activeslots, distances);
	}
}

void func0f168f24(struct prop *prop, bool inchild, struct coord *playerpos, s32 *activeslots, f32 *distances)
{
	s32 i;
	f32 sp128;
	f32 sp124;
	f32 sp120;
	f32 sp116;
	struct model *model;

	for (i = 0; i != 4; i++) {
		if (g_Vars.currentplayer->trackedprops[i].prop == prop
				&& (prop->flags & PROPFLAG_ONTHISSCREENTHISTICK)) {
			model = NULL;

			if (prop->type == PROPTYPE_OBJ
					|| prop->type == PROPTYPE_WEAPON
					|| prop->type == PROPTYPE_DOOR) {
				model = g_Vars.currentplayer->trackedprops[i].prop->obj->model;
			} else {
				if (prop->type == PROPTYPE_CHR
						|| (prop->type == PROPTYPE_PLAYER
							&& playermgrGetPlayerNumByProp(prop) != g_Vars.currentplayernum)) {
					model = g_Vars.currentplayer->trackedprops[i].prop->chr->model;
				}
			}

			if (model) {
				sp124 = -1;
				sp128 = -1;
				sp116 = -2;
				sp120 = -2;

				if (modelGetScreenCoords(model, &sp116, &sp124, &sp120, &sp128)) {
					activeslots[i] = true;
					g_Vars.currentplayer->trackedprops[i].x1 = sp124 - 2;
					g_Vars.currentplayer->trackedprops[i].x2 = sp116 + 2;
					g_Vars.currentplayer->trackedprops[i].y1 = sp128 - 2;
					g_Vars.currentplayer->trackedprops[i].y2 = sp120 + 2;

					distances[i] =
						(prop->pos.f[0] - playerpos->f[0]) * (prop->pos.f[0] - playerpos->f[0]) +
						(prop->pos.f[1] - playerpos->f[1]) * (prop->pos.f[1] - playerpos->f[1]) +
						(prop->pos.f[2] - playerpos->f[2]) * (prop->pos.f[2] - playerpos->f[2]);
				}
			}
		}
	}

	if (prop->child) {
		func0f168f24(prop->child, true, playerpos, activeslots, distances);
	}

	if (inchild && prop->next) {
		func0f168f24(prop->next, inchild, playerpos, activeslots, distances);
	}
}

void lvFindThreats(void)
{
	s32 i;
	struct prop *prop;
	f32 distances[ARRAYCOUNT(g_Vars.currentplayer->trackedprops)] = {0};
	s32 activeslots[ARRAYCOUNT(g_Vars.currentplayer->trackedprops)] = {false};
	struct prop **propptr = g_Vars.endonscreenprops - 1;
	struct coord campos;

	campos.x = g_Vars.currentplayer->cam_pos.x;
	campos.y = g_Vars.currentplayer->cam_pos.y;
	campos.z = g_Vars.currentplayer->cam_pos.z;

	while (propptr >= g_Vars.onscreenprops) {
		prop = *propptr;

		if (prop) {
			func0f168f24(prop, false, &campos, activeslots, distances);
		}

		propptr--;
	}

	for (i = 0; i != ARRAYCOUNT(activeslots); i++) {
		if (!activeslots[i]) {
			g_Vars.currentplayer->trackedprops[i].prop = NULL;
			g_Vars.currentplayer->trackedprops[i].x1 = -1;
			g_Vars.currentplayer->trackedprops[i].x2 = -2;
		}
	}

	propptr = g_Vars.endonscreenprops - 1;

	while (propptr >= g_Vars.onscreenprops) {
		prop = *propptr;

		if (prop) {
			lvFindThreatsForProp(prop, false, &campos, activeslots, distances);
		}

		propptr--;
	}
}

#ifndef PLATFORM_N64
Gfx *lvRenderFPS(Gfx *gdl)
{
	const f32 fps = videoGetAverageFPS();
	const u8 a = 160;
	s32 x = 27, y = 13;
	u32 color;
	char buffer[16];

	if (fps <= 30.f) {
		// red -> yellow
		color = 0xff000000 | a | ((u32)((fps / 30.f) * 255.f) << 16);
	} else if (fps <= 60.f) {
		// yellow -> green
		color = 0x00ff0000 | a | ((u32)((1.f - (fps - 30.f) / 30.f) * 255.f) << 24);
	} else if (fps <= 90.f) {
		// green -> cyan
		color = 0x00ff0000 | a | ((u32)(((fps - 60.f) / 30.f) * 255.f) << 8);
	} else {
		// cyan
		color = 0x00ffff00 | a;
	}

	if (g_CharsNumeric && g_FontNumeric) {
		snprintf(buffer, sizeof buffer, "%.2f", fps);

		gSPSetExtraGeometryModeEXT(gdl++, g_HudAlignModeL);

		gdl = text0f153628(gdl);
		gdl = textRender(gdl, &x, &y, buffer, g_CharsNumeric, g_FontNumeric, color, 0x000000a0, viGetWidth(), viGetHeight(), 0, 0);
		gdl = text0f153780(gdl);

		gSPClearExtraGeometryModeEXT(gdl++, g_HudAlignModeL);
	}

	return gdl;
}

/**
 * The red dot, and how long it has been on.
 *
 * It is drawn before the frame is read back, so it is in the recording as well
 * as on the screen - there is no later moment to draw it in, the capture being
 * the last thing that happens to a frame. That is the trade the setting is for.
 *
 * Only levels draw it. This is the level's render, and the menus have their own,
 * so a recording started from a menu shows nothing until the level appears.
 */
Gfx *lvRenderRecording(Gfx *gdl)
{
	const s32 secs = (s32)recordGetElapsed();
	const s32 dot = 5;
	s32 x = 27, y = 27;
	char buffer[16];

	if (!g_CharsHandelGothicSm || !g_FontHandelGothicSm) {
		return gdl;
	}

	snprintf(buffer, sizeof buffer, "%d:%02d", secs / 60, secs % 60);

	gSPSetExtraGeometryModeEXT(gdl++, g_HudAlignModeL);

	gdl = text0f153628(gdl);

	// Blinking would be the ordinary thing, and it is wrong here: a still frame
	// pulled out of the recording has to say whether it was being recorded.
	gdl = textSetPrimColour(gdl, 0xdd2020c0);
	gDPFillRectangleScaled(gdl++, x, y, x + dot, y + dot);
	gdl = text0f153838(gdl);

	x += dot + 4;
	y -= 1;
	gdl = textRender(gdl, &x, &y, buffer, g_CharsHandelGothicSm, g_FontHandelGothicSm,
			0xffffffc0, 0x000000a0, viGetWidth(), viGetHeight(), 0, 0);

	gdl = text0f153780(gdl);

	gSPClearExtraGeometryModeEXT(gdl++, g_HudAlignModeL);

	return gdl;
}
#endif

/**
 * Renders a complete frame for all players, and also does some other game logic
 * that really doesn't belong here.
 *
 * This function is pretty big, so here's an overview of its structure:
 *
 * if (stage == STAGE_TITLE) {
 *     // title screen rendering
 * } else if (stage == STAGE_BOOTPAKMENU) {
 *     // boot pak menu rendering
 * } else if (stage == STAGE_4MBMENU) {
 *     // 4MB menu rendering
 * } else if (stage == STAGE_CREDITS) {
 *     // credits rendering
 * } else {
 *     for (i = 0; i < numplayers; i++) {
 *         // rendering and logic per player
 *     }
 * }
 * // logic for auto-playing cutscene advancement
 *
 * The player loop takes up the majority of the function. In addition to
 * rendering the scene and HUD, it also handles the following logic:
 * - decreasing dizziness
 * - detecting if the prop being looked at is still valid
 * - pressing Z when using eyespy
 * - opening doors and reloading
 * - random static in the Infiltration intro cutscene
 * - combat boost activation and reverting
 */
#ifndef PLATFORM_N64
/**
 * Whether lvRender() holds the picture this frame and ticks no prop: the
 * level's first five frames, while it settles (lockscreen below). Asked
 * earlier in the frame, from lvTick(), which runs the background lists
 * (chraTickBg()) whatever this says.
 */
bool lvHoldsLevelStart(void)
{
	return (g_Vars.stagenum != STAGE_CITRAINING || (var80087260 <= 0 && g_MenuData.root != MENUROOT_MPSETUP))
		&& g_Vars.lvframenum <= 5
		&& !g_Vars.normmplayerisrunning
		&& g_Vars.tickmode != TICKMODE_CUTSCENE
		&& var80084050 < 6;
}
#endif

Gfx *lvRender(Gfx *gdl)
{
	gSPSegment(gdl++, SPSEGMENT_PHYSICAL, 0x00000000);

#if VERSION >= VERSION_NTSC_1_0
	func0f0d5a7c();
#endif

	if (g_Vars.stagenum == STAGE_TITLE
			|| (g_Vars.stagenum == STAGE_TEST_OLD && titleIsKeepingMode())) {
		gSPDisplayList(gdl++, &var800613a0);

		if (debugIsZBufferDisabled()) {
			gSPDisplayList(gdl++, &var80061360);
		} else {
			gSPDisplayList(gdl++, &var80061380);
		}

		gdl = viPrepareZbuf(gdl);
		gdl = vi0000b1d0(gdl);

		gDPSetScissorFrac(gdl++, 0,
				viGetViewLeft() * 4.0f, viGetViewTop() * 4.0f,
				(viGetViewLeft() + viGetViewWidth()) * 4.0f,
				(viGetViewTop() + viGetViewHeight()) * 4.0f);

		gdl = titleRender(gdl);
		gdl = lvRenderFade(gdl);
	} else if (g_Vars.stagenum == STAGE_BOOTPAKMENU) {
		gSPClipRatio(gdl++, FRUSTRATIO_2);
		gSPDisplayList(gdl++, &var800613a0);
		gSPDisplayList(gdl++, &var80061380);

		setCurrentPlayerNum(0);
		viSetViewPosition(g_Vars.currentplayer->viewleft, g_Vars.currentplayer->viewtop);
		viSetFovAspectAndSize(g_Vars.currentplayer->fovy, g_Vars.currentplayer->aspect,
				g_Vars.currentplayer->viewwidth, g_Vars.currentplayer->viewheight);
		mtx00016748(1);

		gdl = vi0000b1d0(gdl);
		gdl = viRenderViewportEdges(gdl);
		gdl = bgScissorToViewport(gdl);
		gdl = menuRender(gdl);
	} else if (g_Vars.stagenum == STAGE_4MBMENU) {
		gSPClipRatio(gdl++, FRUSTRATIO_2);
		gSPDisplayList(gdl++, &var800613a0);
		gSPDisplayList(gdl++, &var80061380);

		setCurrentPlayerNum(0);

#if VERSION >= VERSION_PAL_BETA
		viSetMode(VIMODE_LO);
		viSetViewPosition(g_Vars.currentplayer->viewleft, g_Vars.currentplayer->viewtop);
		viSetSize(playerGetFbWidth(), playerGetFbHeight());
		viSetBufSize(playerGetFbWidth(), playerGetFbHeight());
		viSetViewSize(playerGetFbWidth(), playerGetFbHeight());
#else
		viSetViewPosition(g_Vars.currentplayer->viewleft, g_Vars.currentplayer->viewtop);
#endif

		viSetFovAspectAndSize(g_Vars.currentplayer->fovy, g_Vars.currentplayer->aspect,
				g_Vars.currentplayer->viewwidth, g_Vars.currentplayer->viewheight);

		mtx00016748(1);

		gdl = vi0000b1d0(gdl);
		gdl = bgScissorToViewport(gdl);
		gdl = menuRender(gdl);

		if (g_Vars.currentplayer->pausemode != PAUSEMODE_UNPAUSED) {
			playerTickPauseMenu();
		}
	} else if (g_Vars.stagenum == STAGE_CREDITS) {
		gSPClipRatio(gdl++, FRUSTRATIO_2);
		gSPDisplayList(gdl++, &var800613a0);
		gSPDisplayList(gdl++, &var80061380);

		setCurrentPlayerNum(0);
		viSetViewPosition(g_Vars.currentplayer->viewleft, g_Vars.currentplayer->viewtop);
		viSetFovAspectAndSize(g_Vars.currentplayer->fovy, g_Vars.currentplayer->aspect,
				g_Vars.currentplayer->viewwidth, g_Vars.currentplayer->viewheight);
		mtx00016748(1);

		gdl = vi0000b1a8(gdl);
		gdl = vi0000b1d0(gdl);
		gdl = viRenderViewportEdges(gdl);
		gdl = creditsDraw(gdl);
	} else {
		// Normal stages
		s32 i;
		s32 playercount;
		Gfx *savedgdl;
#if VERSION >= VERSION_NTSC_1_0
		bool forcesingleplayer = (g_Vars.coopplayernum >= 0 || g_Vars.antiplayernum >= 0)
			&& playerHasSharedViewport(); // (never online: one view a machine, CLAUDE-notes/netplay.md)
#else
		bool forcesingleplayer = (g_Vars.coopplayernum >= 0 || g_Vars.antiplayernum >= 0)
			&& ((g_InCutscene && !g_MainIsEndscreen) || menuGetRoot() == MENUROOT_COOPCONTINUE);
#endif
		struct player *player;
		struct chrdata *chr;
#ifndef PLATFORM_N64
		s32 lastbuilt;
#endif

		playercount = forcesingleplayer ? 1 : PLAYERCOUNT();

		gSPClipRatio(gdl++, FRUSTRATIO_2);

#ifndef PLATFORM_N64
		lastbuilt = -1;
#endif

		for (i = 0; i < playercount; i++) {
			bool islastplayer;
			u32 bluramount = 0;

			savedgdl = gdl;

			if (forcesingleplayer) {
				setCurrentPlayerNum(0);
				g_Vars.currentplayerindex = 0;
				islastplayer = true;
			} else {
				s32 nextplayernum = i + 1;
				setCurrentPlayerNum(playermgrGetPlayerAtOrder(i));
				islastplayer = playercount == nextplayernum;
			}

			if (g_NetMode == NETMODE_CLIENT && netClientRenderPass(i, playercount, &islastplayer)) continue; // netplay: a puppet player's view is not simulated here
			if (g_NetMode == NETMODE_SERVER && netHostRenderPass(i, playercount, &islastplayer)) continue; // netplay: nor an out-of-play seat's on a host

#ifndef PLATFORM_N64
			lastbuilt = g_Vars.currentplayernum;
#endif

#ifndef PLATFORM_N64
			// a mesh's kept pose is drawn under this view's camera, not the last view's
			xblaMeshPassBegin();
#endif

			// Calculate bluramount - this will be used later
			if (g_Vars.tickmode != TICKMODE_CUTSCENE) {
				player = g_Vars.currentplayer;
				chr = player->prop->chr;

				if (chr->blurdrugamount > 0
						&& !g_Vars.currentplayer->invincible
						&& !g_Vars.currentplayer->training) {
					bluramount = (chr->blurdrugamount * 130) / TICKS(5000) + 100;

					if (bluramount > 230) {
						bluramount = 230;
					}

					if (chr->blurdrugamount > TICKS(5000)) {
						chr->blurdrugamount = TICKS(5000);
					}

					chr->blurdrugamount -= g_Vars.lvupdate60 * (chr->blurnumtimesdied + 1);

					if (chr->blurdrugamount < 1) {
						chr->blurdrugamount = 0;
						chr->blurnumtimesdied = 0;
					}

#ifndef PLATFORM_N64
					// reset the drug blur to 0 if it's disabled in MP settings
					if (g_Vars.mplayerisrunning && (g_MpSetup.options & MPOPTION_NODRUGBLUR)) {
						bluramount = 0;
					}

					// ... and the same when the drugged screen is turned off
					// outright, which clears one already under way rather than
					// leaving the player to wait it out. The amount above still
					// runs down, so turning it back on does not restore it.
					if (!modIsTranquilizerEffectOn()) {
						bluramount = 0;
					}
#endif
				}
			}

			bviewSetMotionBlur(bluramount);

			gSPDisplayList(gdl++, &var800613a0);

			if (debugIsZBufferDisabled()) {
				gSPDisplayList(gdl++, &var80061360);
			} else {
				gSPDisplayList(gdl++, &var80061380);
			}

			viSetViewPosition(g_Vars.currentplayer->viewleft, g_Vars.currentplayer->viewtop);
			viSetFovAspectAndSize(g_Vars.currentplayer->fovy, g_Vars.currentplayer->aspect,
					g_Vars.currentplayer->viewwidth, g_Vars.currentplayer->viewheight);
			mtx00016748(g_Vars.currentplayerstats->scale_bg2gfx);
			envTick();
			zbufSwap();
			gdl = viPrepareZbuf(gdl);
			gdl = vi0000b1d0(gdl);
			gdl = bgScissorToViewport(gdl);
			artifactsClear();

			if ((g_Vars.stagenum != STAGE_CITRAINING || (var80087260 <= 0 && g_MenuData.root != MENUROOT_MPSETUP))
					&& g_Vars.lvframenum <= 5
					&& !g_Vars.normmplayerisrunning
					&& g_Vars.tickmode != TICKMODE_CUTSCENE) {
				if (var80084050 < 6) {
					g_Vars.lockscreen = 1;
				}

				var80084050++;
			} else if (g_Vars.currentplayer->gunctrl.loadall
					&& var80075d60 == 2
					&& g_Vars.currentplayer->cameramode != CAMERAMODE_THIRDPERSON
					&& g_Vars.currentplayer->cameramode != CAMERAMODE_EYESPY
					&& var8009dfc0 == 0) {
				g_Vars.currentplayer->gunctrl.loadall = bgunLoadAll();
			}

			if (g_Vars.lockscreen) {
				gdl = bviewDrawMotionBlur(gdl, 0xffffffff, 255);
				g_Vars.lockscreen--;
			} else if (var8009dfc0) {
				gdl = viRenderViewportEdges(gdl);
				gdl = bgScissorToViewport(gdl);
				mtx00016748(1);

				if (g_Vars.currentplayer->menuisactive) {
					gdl = menuRender(gdl);
				}

#ifndef PLATFORM_N64
				// netplay: the feed over a full-screen menu too (an end screen:
				// "NAME is in for the next match", F3 20261009-191306)
				if (g_NetMode != NETMODE_NONE) gdl = netHudRender(gdl);
#endif
			} else {
				if (var80075d60 == 2) {
					gdl = playerUpdateShootRot(gdl);
				}

				gdl = viRenderViewportEdges(gdl);
#ifndef PLATFORM_N64
				gdl = lvRenderTaa(gdl, true);
#endif
				gdl = skyRender(gdl);
#ifndef PLATFORM_N64
				// GoldenEye XBLA's panorama round an HD level, between its sky and its rooms
				gdl = gebeanStageRenderBackdrop(gdl);
#endif
				bgTick();
				lightsTick();
				propsTickPlayer(islastplayer);
				if (g_NetMode == NETMODE_SERVER) netHostNoteVisible(g_Vars.currentplayernum); // netplay H5
				if (!NET_CLIENT) scenarioTickChr(NULL); // netplay C13: scenarios are the host's
				propsSort();
				if (g_NetMode == NETMODE_SERVER) netLagCompPassBegin(); // netplay: a remote player's autoaim and shots see the others where it did
				autoaimTick();
				NET_REMOTE_PASS_BEGIN();
				handsTickAttack();
				NET_REMOTE_PASS_END();
				if (g_NetMode != NETMODE_NONE) netLagCompAimTrace();
				if (g_NetMode == NETMODE_SERVER) netLagCompPassEnd();

#ifndef PLATFORM_N64
				// glares calculated earlier on PC, before prop matrices turn into garbage
				bgCalculateGlaresForVisibleRooms();
#endif

				// Calculate lookingatprop
				if (PLAYERCOUNT() == 1
						|| g_Vars.coopplayernum >= 0
						|| g_Vars.antiplayernum >= 0
						|| (weaponHasFlag(bgunGetWeaponNum(HAND_RIGHT), WEAPONFLAG_AIMTRACK) && bmoveIsInSightAimMode())
#ifndef PLATFORM_N64
						// The laser dot is written by this query. The stock
						// multiplayer shortcut skips it, and netHudAimFrame's
						// temporary query restores the old dot state afterwards.
						|| (bgunLasersightViewActive()
							&& weaponHasFlag3(bgunGetWeaponNum(HAND_RIGHT), WEAPONFLAG3_LASERSIGHT))
#endif
						) {
					g_Vars.currentplayer->lookingatprop.prop = propFindAimingAt(HAND_RIGHT, false, FINDPROPCONTEXT_QUERY);

					if (g_Vars.currentplayer->lookingatprop.prop) {
						if (g_Vars.currentplayer->lookingatprop.prop->type == PROPTYPE_CHR
								|| g_Vars.currentplayer->lookingatprop.prop->type == PROPTYPE_PLAYER) {
							chr = g_Vars.currentplayer->lookingatprop.prop->chr;

							if ((chr->hidden & CHRHFLAG_CLOAKED) && !USINGDEVICE(DEVICE_IRSCANNER)) {
								g_Vars.currentplayer->lookingatprop.prop = NULL;
							}
						} else if (g_Vars.currentplayer->lookingatprop.prop->type == PROPTYPE_OBJ
								|| g_Vars.currentplayer->lookingatprop.prop->type == PROPTYPE_WEAPON
								|| g_Vars.currentplayer->lookingatprop.prop->type == PROPTYPE_DOOR) {
							struct defaultobj *obj = g_Vars.currentplayer->lookingatprop.prop->obj;

							if ((obj->flags3 & OBJFLAG3_REACTTOSIGHT) == 0) {
								if (g_Vars.stagenum != STAGE_CITRAINING
										|| (obj->modelnum != MODEL_TARGET
											&& obj->modelnum != MODEL_CIHUB
											&& obj->modelnum != MODEL_COMHUB)) {
									g_Vars.currentplayer->lookingatprop.prop = NULL;
								}
							}
						} else {
							g_Vars.currentplayer->lookingatprop.prop = NULL;
						}
					}
				} else {
					g_Vars.currentplayer->lookingatprop.prop = NULL;
				}

				if (g_NetMode != NETMODE_NONE) netHudAimFrame(); // netplay: the name of the player under the crosshair

				if (gsetHasFunctionFlags(&g_Vars.currentplayer->hands[0].gset, FUNCFLAG_THREATDETECTOR)) {
					lvFindThreats();
				} else if (weaponHasFlag(bgunGetWeaponNum(HAND_RIGHT), WEAPONFLAG_AIMTRACK)) {
					s32 j;

					if (frIsInTraining()
							&& g_Vars.currentplayer->lookingatprop.prop
							&& bmoveIsInSightAimMode()) {
						func0f1a0924(g_Vars.currentplayer->lookingatprop.prop);
					} else if (lvUpdateTrackedProp(&g_Vars.currentplayer->lookingatprop, -1) == 0) {
						g_Vars.currentplayer->lookingatprop.prop = NULL;
					}

					for (j = 0; j < ARRAYCOUNT(g_Vars.currentplayer->trackedprops); j++) {
						if (!lvUpdateTrackedProp(&g_Vars.currentplayer->trackedprops[j], j)) {
							g_Vars.currentplayer->trackedprops[j].x1 = -1;
							g_Vars.currentplayer->trackedprops[j].x2 = -2;
						}
					}
				}

#ifndef PLATFORM_N64
				// GoldenEye's camera, whose photograph is judged here as the
				// CamSpy's is below: on this frame's own matrices (gegadgets.c)
				gegadgetsAfterProps();
#endif

				// Handle eyespy Z presses (netplay: from here to the pickups,
				// the pass's player's own sounds, silent for another machine's)
				NET_REMOTE_PASS_BEGIN();

				if (g_Vars.currentplayer->eyespy
						&& (g_Vars.currentplayer->devicesactive & ~g_Vars.currentplayer->devicesinhibit & DEVICE_EYESPY)
						&& g_Vars.currentplayer->eyespy->camerabuttonheld) {
					if (g_Vars.currentplayer->eyespy->mode == EYESPYMODE_CAMSPY) {
						objectiveCheckHolograph(400);
						sndStart(var80095200, SFX_CAMSPY_SHUTTER, 0, -1, -1, -1, -1, -1);
					} else if (g_Vars.currentplayer->eyespy->mode == EYESPYMODE_DRUGSPY) {
						if (g_Vars.currentplayer->eyespydarts) {
							// Fire dart
							struct coord direction;
							sndStart(var80095200, SFX_DRUGSPY_FIREDART, 0, -1, -1, -1, -1, -1);
							g_Vars.currentplayer->eyespydarts--;

							direction.x = g_Vars.currentplayer->eyespy->look.x;
							direction.y = g_Vars.currentplayer->eyespy->look.y;
							direction.z = g_Vars.currentplayer->eyespy->look.z;

							projectileCreate(g_Vars.currentplayer->eyespy->prop, 0,
									&g_Vars.currentplayer->eyespy->prop->pos, &direction, WEAPON_TRANQUILIZER, NULL);
						} else {
							// No dart ammo
							sndStart(var80095200, SFX_FIREEMPTY, 0, -1, -1, -1, -1, -1);
						}
					} else { // EYESPYMODE_BOMBSPY
						struct coord vel = {0, 0, 0};
						struct gset gset = {WEAPON_GRENADE, 0, 0, FUNC_PRIMARY};
						explosionCreateSimple(g_Vars.currentplayer->eyespy->prop,
								&g_Vars.currentplayer->eyespy->prop->pos,
								g_Vars.currentplayer->eyespy->prop->rooms,
								EXPLOSIONTYPE_DRAGONBOMBSPY, 0);
						chrBeginDeath(g_Vars.currentplayer->eyespy->prop->chr, &vel, 0, 0, &gset, false, 0);
					}
				}

				// Handle opening doors, jumping and reloading
				if (g_Vars.currentplayer->bondactivateorreload & JO_ACTION_ACTIVATE) {
					if (!currentPlayerInteract(false)) {
#ifndef PLATFORM_N64
						// n64 behavior: interact sucessful, cancel reload
						if (!PLAYER_EXTCFG().extcontrols || PLAYER_EXTCFG().usereloads) {
							g_Vars.currentplayer->bondactivateorreload = (g_Vars.currentplayer->bondactivateorreload & ~JO_ACTION_RELOAD);
						}
#endif
					}
#ifndef PLATFORM_N64
					else {
						// Jump shares the use button, and loses to it. This is
						// the same test the door itself gets: currentPlayerInteract()
						// returns true only when propFindForInteract() found
						// nothing in front of the player to open or operate, so
						// a press that reached a door - even a locked one - is
						// spent on the door and never becomes a jump. Nor does
						// the trigger of a gadget that fires to activate.
						if (!(g_Vars.currentplayer->bondactivateorreload & JO_ACTION_FROMTRIGGER)) {
							bwalkTryJump();
						}
					}
#endif
				} else if (g_Vars.currentplayer->eyespy
						&& g_Vars.currentplayer->eyespy->active
						&& g_Vars.currentplayer->eyespy->opendoor) {
					currentPlayerInteract(true);
					g_Vars.currentplayer->bondactivateorreload = (g_Vars.currentplayer->bondactivateorreload & ~JO_ACTION_RELOAD);
				}

				if (g_Vars.currentplayer->bondactivateorreload & JO_ACTION_RELOAD) {
					if (g_Vars.currentplayer->hands[HAND_RIGHT].state != HANDSTATE_RELOAD) {
						bgunReloadIfPossible(HAND_RIGHT);
					}
					if (g_Vars.currentplayer->hands[HAND_LEFT].state != HANDSTATE_RELOAD) {
						bgunReloadIfPossible(HAND_LEFT);
					}
					g_Vars.currentplayer->bondactivateorreload = (g_Vars.currentplayer->bondactivateorreload & ~JO_ACTION_RELOAD);
				}

				propsTestForPickup();
#ifndef PLATFORM_N64
				// GoldenEye's infinite ammo tops the ammunition up as its frame
				// is drawn (lvRender()'s set_max_ammo_for_cur_player()), after
				// the pickups: a reload's draw on the ammunition lets a crate or
				// gun of that ammunition be picked up in that frame, which
				// Perfect Dark's top-up in the gun's tick never left (F3
				// 20261011-061056, Egyptian's golden bullets)
				if (cheatIsActive(CHEAT_UNLIMITEDAMMO) && !cheatIsActive(CHEAT_UNLIMITEDAMMONORELOADS)
						&& modloaderStageIsRemake(g_Vars.stagenum)
						&& g_Vars.tickmode == TICKMODE_NORMAL && g_Vars.lvupdate240 > 0) {
					bgunGiveMaxAmmo(false);
				}
#endif
				NET_REMOTE_PASS_END();

				gdl = bgRender(gdl);
				chr0f028498(var80075d68 == 15 || g_AnimHostEnabled);
				gdl = propsRenderBeams(gdl);
#ifndef PLATFORM_N64
				gdl = geHitPuffRender(gdl);
#endif
				gdl = shardsRender(gdl);
				gdl = sparksRender(gdl);
				gdl = weatherRender(gdl);

				if (g_NbombsActive) {
					gdl = nbombsRender(gdl);
				}

#ifndef PLATFORM_N64
				gdl = lvRenderTaa(gdl, false);
#endif

				if (var80075d60 == 2) {
					NET_REMOTE_PASS_BEGIN();
					gdl = playerRenderHud(gdl);
					NET_REMOTE_PASS_END();

#ifdef DEBUG
					gdl = lvRenderManPosIfEnabled(gdl);
#endif
				} else {
					gdl = boltbeamsRender(gdl);

					if (g_Vars.currentplayer->visionmode != VISIONMODE_XRAY) {
						gdl = bgRenderArtifacts(gdl);
					}
				}

				if (g_DebugScreenshotRgb <= 0) {
					static struct sndstate *g_CutsceneStaticAudioHandle = NULL;
					static s32 g_CutsceneStaticTimer = 100;
					static u8 g_CutsceneStaticActive = false;
					bool cutscenehasstatic = false;
					u32 alpha;

					if (g_Vars.tickmode == TICKMODE_CUTSCENE) {
						// This chunk of code is unreachable
						// (STAGE_TEST_OLD is not used)
#if VERSION < VERSION_PAL_BETA
						if (g_Vars.stagenum == STAGE_TEST_OLD) {
							f32 frac = 0;
							u32 colour;
							s32 endframe = animGetNumFrames(g_CutsceneAnimNum) - 1;

							colour = 0;

							if (g_CutsceneCurAnimFrame60 < 90) {
								frac = 1.0f - (f32)g_CutsceneCurAnimFrame60 / 90.0f;
							}

							if (g_CutsceneAnimNum != ANIM_CUT_OLD_TITLE_CAM_04) {
								if (g_CutsceneCurAnimFrame60 > endframe - 90) {
									frac = (g_CutsceneCurAnimFrame60 - endframe + 90) / 90.0f;
								}
							} else {
								if (g_CutsceneCurAnimFrame60 > endframe - 30) {
									colour = 0xffffff00;
									frac = (g_CutsceneCurAnimFrame60 - endframe + 30) / 30.0f;
								}
							}

							if (frac > 0) {
								alpha = 255 * frac;

								gDPPipeSync(gdl++);
								gDPSetRenderMode(gdl++, G_RM_CLD_SURF, G_RM_CLD_SURF2);
								gDPSetCombineMode(gdl++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
								gDPSetPrimColorViaWord(gdl++, 0, 0, colour | alpha);

								gDPFillRectangle(gdl++,
									viGetViewLeft(),
									viGetViewTop(),
									viGetViewLeft() + viGetViewWidth(),
									viGetViewTop() + viGetViewHeight());

								gdl = text0f153838(gdl);
							}
						}
#endif

						// Handle visual effects in cutscenes
						switch (g_CutsceneAnimNum) {
						case ANIM_CUT_CAVE_INTRO_CAM:
							// Horizon scanner in Air Base intro
							if (g_CutsceneCurAnimFrame60 > 839 && g_CutsceneCurAnimFrame60 < 1411) {
								gdl = bviewDrawHorizonScanner(gdl);
							}
							break;
						case ANIM_CUT_LUE_INTRO_CAM_01:
						case ANIM_CUT_LUE_INTRO_CAM_02:
						case ANIM_CUT_LUE_INTRO_CAM_03:
							{
								// Show static randomly in Infiltration intro
								s32 cutscenestatic = 0;
								cutscenehasstatic = true;

								if (g_CutsceneStaticAudioHandle == NULL) {
									sndStart(var80095200, SFX_INFIL_STATIC_LONG, &g_CutsceneStaticAudioHandle, -1, -1, -1, -1, -1);
								}

								g_CutsceneStaticTimer -= g_Vars.diffframe60;

								if (g_CutsceneStaticTimer < 0) {
									g_CutsceneStaticTimer = rngRandom() % TICKS(200) + TICKS(40);
									g_CutsceneStaticActive = false;
								}

								gdl = bviewDrawFilmInterlace(gdl, 0xffffffff, 0xffffffff);

								if (g_CutsceneStaticTimer < TICKS(15)) {
									if (g_CutsceneStaticActive == false) {
										g_CutsceneStaticActive = true;
										sndStart(var80095200, SFX_INFIL_STATIC_MEDIUM, NULL, -1, -1, -1, -1, -1);
									}

									cutscenestatic = 225 - g_CutsceneStaticTimer * PALUP(10);
								}

								// Consider a single frame of static, separate
								// to the main static above
								if (rngRandom() % 60 == 1) {
									cutscenestatic = 255;
									sndStart(var80095200, SFX_INFIL_STATIC_SHORT, NULL, -1, -1, -1, -1, -1);
								}

								if (cutscenestatic) {
									gdl = bviewDrawStatic(gdl, 0xffffffff, cutscenestatic);
								}
							}
							break;
						}
					}

					if (g_CutsceneStaticAudioHandle && !cutscenehasstatic) {
						audioStop(g_CutsceneStaticAudioHandle);
					}

					// Slayer rocket shows static when flying out of bounds
					if (g_Vars.currentplayer->visionmode == VISIONMODE_SLAYERROCKET
							&& g_Vars.tickmode != TICKMODE_CUTSCENE) {
						gdl = bviewDrawSlayerRocketInterlace(gdl, 0xffffffff, 0xffffffff);

						if (g_Vars.currentplayer->badrockettime > 0) {
							u32 slayerstatic = g_Vars.currentplayer->badrockettime * 255 / TICKS(90);

							if (slayerstatic > 255) {
								slayerstatic = 255;
							}

							gdl = bviewDrawStatic(gdl, 0x4fffffff, slayerstatic);
						}
					}

#if VERSION >= VERSION_NTSC_1_0
					if (g_Vars.currentplayer->visionmode == VISIONMODE_SLAYERROCKETSTATIC) {
						gdl = bviewDrawStatic(gdl, 0x4fffffff, 255);
						g_Vars.currentplayer->visionmode = VISIONMODE_NORMAL;
					}
#endif

					if (g_Vars.currentplayer->visionmode == VISIONMODE_XRAY
							&& g_Vars.tickmode != TICKMODE_CUTSCENE) {
						s32 xraything = 99;

						if (g_Vars.currentplayer->erasertime < TICKS(200)) {
#if PAL
							xraything = 249 - ((g_Vars.currentplayer->erasertime * 180 / 50) >> 2);
#else
							xraything = 249 - (g_Vars.currentplayer->erasertime * 3 >> 2);
#endif
						}

						gdl = bviewDrawZoomBlur(gdl, 0xffffffff, xraything, 1.05f, 1.05f);
					}

					// Handle combat boosts
					if ((g_Vars.speedpillchange > 0 && g_Vars.speedpillchange < (PAL ? 26 : 30))
							|| (g_Vars.speedpillwant && !g_Vars.speedpillon)
							|| (!g_Vars.speedpillwant && g_Vars.speedpillon)) {
						if (g_Vars.speedpillchange == (PAL ? 26 : 30) && !g_Vars.speedpillwant) {
							NET_REMOTE_PASS_BEGIN();
							sndStart(var80095200, lvGetSlowMotionType() ? SFX_JO_BOOST_ACTIVATE : SFX_ARGH_JO_02AD, 0, -1, -1, -1, -1, -1);
							NET_REMOTE_PASS_END();
						}

						if (g_Vars.speedpillchange < (PAL ? 13 : 15)) {
							gdl = bviewDrawZoomBlur(gdl, 0xffffffff,
									g_Vars.speedpillchange * 180 / (PAL ? 13 : 15),
									(f32)g_Vars.speedpillchange * (PAL ? 0.023076923564076f : 0.02000000141561f) + 1.1f,
									(f32)g_Vars.speedpillchange * (PAL ? 0.023076923564076f : 0.02000000141561f) + 1.1f);
							gdl = playerDrawFade(gdl, 0xff, 0xff, 0xff,
									g_Vars.speedpillchange * (PAL ? 0.0076923076994717f : 0.0066666668280959f));
						} else {
							gdl = bviewDrawZoomBlur(gdl, 0xffffffff,
									((PAL ? 26 : 30) - g_Vars.speedpillchange) * 180 / (PAL ? 13 : 15),
									(f32)((PAL ? 26 : 30) - g_Vars.speedpillchange) * (PAL ? 0.023076923564076f : 0.02000000141561f) + 1.1f,
									(f32)((PAL ? 26 : 30) - g_Vars.speedpillchange) * (PAL ? 0.023076923564076f : 0.02000000141561f) + 1.1f);
							gdl = playerDrawFade(gdl, 0xff, 0xff, 0xff,
									((PAL ? 26.0f : 30.0f) - g_Vars.speedpillchange) * (PAL ? 0.0076923076994717f : 0.0066666668280959f));
						}

#ifndef PLATFORM_N64
						// netplay: the machine's own player's pass, which on
						// a client is not player 0's: there the boost never
						// came on, so its clock (bgunTickBoost) never ran
						// down and the boost never ended (F3 20261010-071659)
						if (NET_LOCAL_UI(g_Vars.currentplayernum)) {
#else
						if (g_Vars.currentplayernum == 0) {
#endif
							if (g_Vars.speedpillwant) {
								g_Vars.speedpillchange++;
							} else {
								g_Vars.speedpillchange--;
							}
						}

						if (g_Vars.speedpillchange > (PAL ? 26 : 30)) {
							g_Vars.speedpillchange = (PAL ? 26 : 30);
						} else if (g_Vars.speedpillchange < 0) {
							g_Vars.speedpillchange = 0;
						}
					}

					if (g_Vars.speedpillchange > (PAL ? 13 : 15)) {
						g_Vars.speedpillon = true;
					} else {
						g_Vars.speedpillon = false;
					}

					if (bluramount) {
						bviewClearMotionBlur();
						gdl = bviewDrawMotionBlur(gdl, 0xffffffff, bluramount);
					}

					// Handle blur effect in cutscenes (Extraction intro?)
					if (g_Vars.tickmode == TICKMODE_CUTSCENE) {
						f32 cutsceneblurfrac = playerGetCutsceneBlurFrac();

						if (cutsceneblurfrac > 0) {
#if VERSION < VERSION_PAL_BETA
							u32 stack;
#endif
							gdl = bviewDrawMotionBlur(gdl, 0xffffff00, cutsceneblurfrac * 255);
						}
					}

#if VERSION >= VERSION_PAL_FINAL
					if (bluramount);
					if (bluramount);
					if (bluramount);
#elif VERSION >= VERSION_NTSC_1_0
					if (bluramount);
					if (bluramount);
#else
					if (bluramount);
					if (bluramount);
					if (bluramount);
#endif

					if (debugGetMotionBlur() == 1) {
						gdl = bviewDrawMotionBlur(gdl, 0xffffff00, 128);
					} else if (debugGetMotionBlur() == 2) {
						gdl = bviewDrawMotionBlur(gdl, 0xffffff00, 192);
					} else if (debugGetMotionBlur() == 3) {
						gdl = bviewDrawMotionBlur(gdl, 0xffffff00, 230);
					}

					// Render white when teleporting
					if (g_Vars.currentplayer->teleportstate > TELEPORTSTATE_INACTIVE) {
						alpha = 0;

						if (g_Vars.currentplayer->teleportstate == TELEPORTSTATE_WHITE) {
							alpha = 255;
						}

						if (g_Vars.currentplayer->teleportstate == TELEPORTSTATE_EXITING
								&& g_Vars.currentplayer->teleporttime < 16) {
							alpha = -g_Vars.currentplayer->teleporttime * 16 + 240;
						}

						if (g_Vars.currentplayer->teleportstate == TELEPORTSTATE_ENTERING) {
							if (g_Vars.currentplayer->teleporttime > 32) {
								alpha = g_Vars.currentplayer->teleporttime * 16 - 512;
							}

							if (g_Vars.currentplayer->teleporttime == 48) {
								alpha = 255;
							}
						}

						if (alpha) {
							gdl = text0f153628(gdl);
							gdl = text0f153a34(gdl,
									viGetViewLeft(), viGetViewTop(),
									viGetViewLeft() + viGetViewWidth(),
									viGetViewTop() + viGetViewHeight(), 0xffffff00 | alpha);
							gdl = text0f153780(gdl);
						}
					}
				}

#if VERSION >= VERSION_NTSC_1_0
				gdl = scenarioRenderHud(gdl);
				gdl = lvRenderFade(gdl);
#ifndef PLATFORM_N64
				// GoldenEye rolls its credits over the fade (bondview2.c)
				gdl = gecreditsRender(gdl);
#endif
#else
				gdl = lvRenderFade(gdl);
				gdl = scenarioRenderHud(gdl);
#endif

				if (g_FrIsValidWeapon) {
					gdl = frRenderHud(gdl);
				}

				if (debugGetTilesDebugMode() != 0
						|| debugGetPadsDebugMode() != 0
						|| debug0f11eea8()
						|| debug0f11ef80()
						|| debugIsChrStatsEnabled()
						|| debug0f11ee40()) {
#if VERSION < VERSION_NTSC_1_0
					RoomNum spc8[21];
					RoomNum spb0[11];
					RoomNum sp9c[10];
					s32 j;

					sp9c[0] = g_Vars.currentplayer->memcamroom;
					sp9c[1] = -1;

					for (j = 0; sp9c[j] != -1; j++) {
						spc8[j] = sp9c[j];
					}

					spc8[j] = -1;

					for (j = 0; sp9c[j] != -1; j++) {
						bgRoomGetNeighbours(sp9c[j], spb0, 10);
						roomsAppend(spb0, spc8, 20);
					}

					if (debugIsChrStatsEnabled()) {
						gdl = chrsRenderChrStats(gdl, spc8);
					}
#endif
				}

				gdl = skyRenderOverexposure(gdl);
#ifndef PLATFORM_N64
				if (g_Vars.normmplayerisrunning) {
					gdl = killfeedRender(gdl); // "Killer [Weapon] Victim" at the top right
				}
#endif
				gdl = amRender(gdl);
				mtx00016748(1);

				if (g_Vars.currentplayer->menuisactive) {
					gdl = menuRender(gdl);
				}

				mtx00016748(g_Vars.currentplayerstats->scale_bg2gfx);

				if (g_Vars.mplayerisrunning) {
					gdl = mpRenderModalText(gdl);
				}

#ifndef PLATFORM_N64
				if (g_NetMode != NETMODE_NONE) gdl = netHudRender(gdl); // netplay: joins and leaves, the chat, the players
#endif

				if (g_Vars.currentplayer->dostartnewlife && !(NET_CLIENT && g_Vars.currentplayer->isdead)) { // netplay C15: a respawn is the host's
					playerStartNewLife();
				}
			}

			artifactsTick();

			if ((g_Vars.coopplayernum >= 0 || g_Vars.antiplayernum >= 0)
#if VERSION >= VERSION_NTSC_1_0
					&& playerHasSharedViewport()
#else
					&& ((g_InCutscene && !g_MainIsEndscreen) || menuGetRoot() == MENUROOT_COOPCONTINUE)
#endif
					&& g_Vars.currentplayernum != 0) {
				gdl = savedgdl;
			}

#ifndef PLATFORM_N64
			// netplay: a view nobody here looks at is simulated, not drawn
			if (g_NetMode != NETMODE_NONE && netDiscardPass(g_Vars.currentplayernum)) gdl = savedgdl;
#endif
		} // end of player loop

#ifndef PLATFORM_N64
		// netplay: a skipped view (an open seat on a host, a puppet on a
		// client) is last in the order, and lvTick's AI ran with it current:
		// its camera matrices were never built, so a guard spawned off screen
		// read a NULL world-to-screen matrix (crash 20261010-125706, GoldenEye
		// Facility co-op hosted alone). The last view built is current, as it
		// is offline.
		if (g_NetMode != NETMODE_NONE && lastbuilt >= 0 && g_Vars.currentplayernum != lastbuilt) {
			setCurrentPlayerNum(lastbuilt);
		}
#endif
	} // end of stage if-statements

	if (g_Vars.autocutplaying && g_Vars.autocutfinished) {
		g_Vars.autocutplaying = false;
		g_Vars.autocutfinished = false;

		if (g_Vars.autocutgroupskip) {
			g_Vars.autocutgroupcur = -1;
			g_Vars.autocutgroupleft = 0;
		}

		if (g_Vars.autocutgroupcur < 0 && g_Vars.autocutgroupleft <= 0) {
			mainChangeToStage(STAGE_TITLE);
		}
	}

	// Advance the cutscenes when autoplaying
	if (!g_Vars.autocutplaying && g_Vars.autocutgroupcur >= 0 && g_Vars.autocutgroupleft > 0) {
		hudmsgRemoveAll();

		g_Vars.autocutnum = g_Cutscenes[g_Vars.autocutgroupcur].scene;

#if VERSION < VERSION_NTSC_1_0
		if (mainGetStageNum() != g_Cutscenes[g_Vars.autocutgroupcur].stage)
#endif
		{
			g_MissionConfig.iscoop = false;
			g_Vars.mplayerisrunning = false;
			g_Vars.normmplayerisrunning = false;
			g_Vars.bondplayernum = 0;
			g_Vars.coopplayernum = -1;
			g_Vars.antiplayernum = -1;
			g_MissionConfig.isanti = false;
			setNumPlayers(1);
			titleSetNextMode(TITLEMODE_SKIP);
			g_MissionConfig.difficulty = DIFF_A;
			lvSetDifficulty(DIFF_A);
			g_MissionConfig.stageindex = g_Cutscenes[g_Vars.autocutgroupcur].mission;
			g_MissionConfig.stagenum = g_Cutscenes[g_Vars.autocutgroupcur].stage;
			titleSetNextStage(g_Cutscenes[g_Vars.autocutgroupcur].stage);
			mainChangeToStage(g_Cutscenes[g_Vars.autocutgroupcur].stage);
		}

		g_Vars.autocutgroupleft--;

		if (g_Vars.autocutgroupleft > 0) {
			g_Vars.autocutgroupcur++;
		} else {
			g_Vars.autocutgroupcur = -1;
		}
	}

	gDPSetScissor(gdl++, G_SC_NON_INTERLACE, 0, 0, viGetWidth(), viGetHeight());

#ifndef PLATFORM_N64
	// On the way back to GE Plus's folder (a mission or cinema it started,
	// over): the Institute is only the stage the folder opens on, and its
	// first frames were drawn before menuTick() blacked the screen - the
	// stage change's own vi reconfigure unblacks it (F3 20260926-223215).
	// And the other way (F3 20260928-225317): the folder put away for a level
	// it started, and the Institute under it drawn until the stage changes.
	if ((g_Vars.stagenum == STAGE_CITRAINING && var80087260 > 0 && !gexFrontIsActive()
			&& (gexFrontWantsMain() || gecinemaWantsFolder()))
			|| (!gexFrontIsActive() && gexFrontLeavingForLevel())) {
		gdl = text0f153628(gdl);
		gdl = textSetPrimColour(gdl, 0x000000ff);
		gDPFillRectangle(gdl++, 0, 0, viGetWidth(), viGetHeight());
		gdl = text0f153838(gdl);
	}

	if (videoGetDisplayFPS()) {
		gdl = lvRenderFPS(gdl);
	}

	if (recordShowsIndicator()) {
		gdl = lvRenderRecording(gdl);
	}
#endif

#if VERSION < VERSION_NTSC_1_0
	if ((uintptr_t)gdl < (uintptr_t)g_GfxBuffers[g_GfxActiveBufferIndex]
			|| (uintptr_t)gdl > (uintptr_t)g_GfxBuffers[g_GfxActiveBufferIndex + 1]) {
		crashSetMessage("lv.c Master DL overrun!");
		CRASH();
	}
#endif

	return gdl;
}

const char var7f1b7730[] = "fr: %d\n";

u32 g_CutsceneTime240_60 = 0;

#if VERSION >= VERSION_NTSC_1_0
u32 var800840a8 = 0;
u32 var800840ac = 0;
u32 var800840b0 = 0;
#else
u32 var80086930nb = 0;
u32 var800840a8 = 0;
u32 var800840ac = 0;
u32 var800840b0 = 0;
#endif

u32 var800840b4 = 0;
u32 var800840b8 = 0;
u32 var800840bc = 0;

void lvUpdateSoloHandicaps(void)
{
	if (g_Vars.antiplayernum >= 0) {
		if (g_Difficulty == DIFF_A) {
			g_CctvWaitScale = 2;
			g_CctvDamageRxScale = 2;
			g_AutogunAccuracyScale = 0.5f;
			g_AutogunDamageTxScale = 0.5f;
			g_AutogunDamageRxScale = 2;
			g_EnemyAccuracyScale = 0.5f;
			g_PlayerDamageRxScale = 0.35f;
			g_PlayerDamageTxScale = 4;
			g_ExplosionDamageTxScale = 0.25f;
			g_AutoAimScale = 1.5f;
			g_AmmoQuantityScale = 3;
			g_AttackWalkDurationScale = 0.2f;
		} else if (g_Difficulty == DIFF_SA) {
			g_CctvWaitScale = 2;
			g_CctvDamageRxScale = 1.5f;
			g_AutogunAccuracyScale = 0.5f;
			g_AutogunDamageTxScale = 0.5f;
			g_AutogunDamageRxScale = 1.5f;
			g_EnemyAccuracyScale = 0.6f;
			g_PlayerDamageRxScale = 0.5f;
			g_PlayerDamageTxScale = 3;
			g_ExplosionDamageTxScale = 0.25f;
			g_AutoAimScale = 1.1f;
			g_AmmoQuantityScale = 2.5f;
			g_AttackWalkDurationScale = 0.5f;
		} else {
			g_CctvWaitScale = 2;
			g_CctvDamageRxScale = 1;
			g_AutogunAccuracyScale = 0.5f;
			g_AutogunDamageTxScale = 0.5f;
			g_AutogunDamageRxScale = 1;
			g_EnemyAccuracyScale = 0.7f;
			g_PlayerDamageRxScale = 0.65f;
			g_PlayerDamageTxScale = 2;
			g_ExplosionDamageTxScale = 0.25f;
			g_AutoAimScale = 0.75f;
			g_AmmoQuantityScale = 2;
			g_AttackWalkDurationScale = 1;
		}
	} else if (g_Vars.coopplayernum >= 0) {
		if (g_Difficulty == DIFF_A) {
			g_CctvWaitScale = 2;
			g_CctvDamageRxScale = 2;
			g_AutogunAccuracyScale = 0.5f;
			g_AutogunDamageTxScale = 0.5f;
			g_AutogunDamageRxScale = 2;
			g_EnemyAccuracyScale = 0.6f;
			g_PlayerDamageRxScale = 0.5f;
			g_PlayerDamageTxScale = 2;
			g_ExplosionDamageTxScale = 0.25f;
			g_AutoAimScale = 1.5f;
			g_AmmoQuantityScale = 2;
			g_AttackWalkDurationScale = 0.2f;
		} else if (g_Difficulty == DIFF_SA) {
			g_CctvWaitScale = 1;
			g_CctvDamageRxScale = 1;
			g_AutogunAccuracyScale = 0.75f;
			g_AutogunDamageTxScale = 1;
			g_AutogunDamageRxScale = 1;
			g_EnemyAccuracyScale = 0.75f;
			g_PlayerDamageRxScale = 1;
			g_PlayerDamageTxScale = 1;
			g_ExplosionDamageTxScale = 1;
#if VERSION >= VERSION_JPN_FINAL
			g_AutoAimScale = 0.75f;
#else
			g_AutoAimScale = g_Jpn ? 1.1f : 0.75f;
#endif
			g_AmmoQuantityScale = 1.5f;
			g_AttackWalkDurationScale = 0.5f;
		} else {
			g_CctvWaitScale = 1;
			g_CctvDamageRxScale = 1;
			g_AutogunAccuracyScale = 1;
			g_AutogunDamageTxScale = 1.5f;
			g_AutogunDamageRxScale = 1;
			g_EnemyAccuracyScale = 1.5f;
			g_PlayerDamageRxScale = 1.5f;
			g_PlayerDamageTxScale = 1;
			g_ExplosionDamageTxScale = 1.5f;
#if VERSION >= VERSION_JPN_FINAL
			g_AutoAimScale = 0.2f;
#else
			g_AutoAimScale = g_Jpn ? 0.75f : 0.2f;
#endif
			g_AmmoQuantityScale = 1;
			g_AttackWalkDurationScale = 1;
		}
	} else {
		if (g_Difficulty == DIFF_A) {
			f32 totalhealth;
			f32 frac = 1;

			if (g_Vars.coopplayernum < 0 && g_Vars.antiplayernum < 0) {
				totalhealth = playerGetHealthFrac() + playerGetShieldFrac();

				if (totalhealth <= 0.125f) {
					frac = 0.5f;
				} else if (totalhealth <= 0.6f) {
					frac = (totalhealth - 0.125f) * 0.5f / 0.47500002384186f + 0.5f;
				}
			}

			g_CctvWaitScale = 2;
			g_CctvDamageRxScale = 2;
			g_AutogunAccuracyScale = 0.5f * frac;
			g_AutogunDamageTxScale = 0.5f * frac;
			g_AutogunDamageRxScale = 2;
			g_EnemyAccuracyScale = 0.6f;
			g_PlayerDamageRxScale = 0.5f * frac;
			g_PlayerDamageTxScale = 2;
			g_ExplosionDamageTxScale = 0.25f * frac;
			g_AutoAimScale = 1.5f;
			g_AmmoQuantityScale = 2;
			g_AttackWalkDurationScale = 0.2f;
		} else if (g_Difficulty == DIFF_SA) {
			g_CctvWaitScale = 1;
			g_CctvDamageRxScale = 1;
			g_AutogunAccuracyScale = 0.75f;
			g_AutogunDamageTxScale = 0.75f;
			g_AutogunDamageRxScale = 1;
			g_EnemyAccuracyScale = 0.8f;
			g_PlayerDamageRxScale = 0.6f;
			g_PlayerDamageTxScale = 1;
			g_ExplosionDamageTxScale = 0.75f;
#if VERSION >= VERSION_JPN_FINAL
			g_AutoAimScale = 0.75f;
#else
			g_AutoAimScale = g_Jpn ? 1.1f : 0.75f;
#endif
			g_AmmoQuantityScale = 1.5f;
			g_AttackWalkDurationScale = 0.5f;
		} else if (g_Difficulty == DIFF_PA) {
			g_CctvWaitScale = 1;
			g_CctvDamageRxScale = 1;
			g_AutogunAccuracyScale = 1;
			g_AutogunDamageTxScale = 1;
			g_AutogunDamageRxScale = 1;
			g_EnemyAccuracyScale = 1.175f;
			g_PlayerDamageRxScale = 1;
			g_PlayerDamageTxScale = 1;
			g_ExplosionDamageTxScale = 1;
#if VERSION >= VERSION_JPN_FINAL
			g_AutoAimScale = 0.2f;
#else
			g_AutoAimScale = g_Jpn ? 0.75f : 0.2f;
#endif
			g_AmmoQuantityScale = 1;
			g_AttackWalkDurationScale = 1;
		} else if (g_Difficulty == DIFF_PD) {
			g_CctvWaitScale = 1;
			g_CctvDamageRxScale = 1;
			g_AutogunAccuracyScale = 1;
			g_AutogunDamageTxScale = 1;
			g_AutogunDamageRxScale = 1;
			g_EnemyAccuracyScale = 1.1f;
			g_PlayerDamageRxScale = 1;
			g_PlayerDamageTxScale = 1;
			g_ExplosionDamageTxScale = 1;
			g_AutoAimScale = 1;
			g_AmmoQuantityScale = 1;
			g_AttackWalkDurationScale = 1;
		}

#ifndef PLATFORM_N64
		// GE Plus: GoldenEye's own lvlSetMultipliersForDifficulty(), read out of
		// its ROM (0x7f0be8d0). Its guards aim at 0.6, 0.75, 1 and 1 of a shot
		// and hurt at 0.5 (scaled down on low health, as here), 0.75, 1 and 1;
		// 007 is 00 Agent's under the sliders. Every other multiplier of it is
		// Perfect Dark's already. Its 00 Agent and 007 are DIFF_PA here, whose
		// guards aim 1.175, and Secret Agent's aimed 0.8 and hurt 0.6.
		if (modloaderStageIsRemake(g_Vars.stagenum)) {
			if (g_Difficulty == DIFF_SA) {
				g_EnemyAccuracyScale = 0.75f;
				g_PlayerDamageRxScale = 0.75f;
			} else if (g_Difficulty >= DIFF_PA) {
				g_EnemyAccuracyScale = 1;
				g_PlayerDamageRxScale = 1;
			}

			// GoldenEye's 007 auto-aims at 1.0 on every cartridge; played as
			// PD Mode on DIFF_PA it had 00 Agent's 0.2 from above
			if (g_Difficulty == DIFF_PA && g_MissionConfig.pdmode) {
				g_AutoAimScale = 1;
			}

			// The Japanese cartridge widens auto-aim's reach on Secret Agent
			// (1.1, not 0.75) and 00 Agent (0.75, not 0.2) - the decomp's
			// lv.c under j_text_trigger. Agent's 1.5 and 007's 1.0 are the
			// same on both. The US figures are Perfect Dark's already, and
			// its early JPN build had the same switch (g_Jpn above).
			if (gexFrontIsJapanese()) {
				if (g_Difficulty == DIFF_SA) {
					g_AutoAimScale = 1.1f;
				} else if (g_Difficulty == DIFF_PA && !g_MissionConfig.pdmode) {
					g_AutoAimScale = 0.75f;
				}
			}
		}
#endif
	}
}

#if PIRACYCHECKS

#if PAL
#define SUBAMOUNT 6661
#else
#define SUBAMOUNT 54321
#endif

s32 sub54321(s32 value)
{
	return value - SUBAMOUNT;
}
#endif

void lvUpdateCutsceneTime(void)
{
	if (g_Vars.in_cutscene) {
		g_CutsceneTime240_60 += g_Vars.lvupdate60;
		return;
	}

	g_CutsceneTime240_60 = 0;
}

s32 lvGetSlowMotionType(void)
{
#if PIRACYCHECKS
#if PAL
	u32 addr = sub54321(0xb0000340 + SUBAMOUNT);
	u32 actual;
	u32 expected = sub54321(0x0330c820 + SUBAMOUNT);
#else
	u32 addr = sub54321(0xb0000a5c + SUBAMOUNT);
	u32 actual;
	u32 expected = sub54321(0x1740fff9 + SUBAMOUNT);
#endif

	osPiReadIo(addr, &actual);

	if (actual != expected) {
		u32 *ptr = (u32 *)&rspbootTextStart;
		u32 *end = (u32 *)(uintptr_t)ptr + 1024;

		while (ptr < end) {
			*ptr += 8;
			ptr++;
		}
	}
#endif

	if (g_Vars.normmplayerisrunning) {
		if (g_MpSetup.options & MPOPTION_SLOWMOTION_ON) {
			return SLOWMOTION_ON;
		}
		if (g_MpSetup.options & MPOPTION_SLOWMOTION_SMART) {
			return SLOWMOTION_SMART;
		}
	} else {
		if (g_ModSlowMotionCheat >= 0 && cheatIsActive(g_ModSlowMotionCheat)) {
			return SLOWMOTION_ON;
		}
		if (debugGetSlowMotion() == SLOWMOTION_ON) {
			return SLOWMOTION_ON;
		}
		if (debugGetSlowMotion() == SLOWMOTION_SMART) {
			return SLOWMOTION_SMART;
		}
	}

	return SLOWMOTION_OFF;
}

#ifndef PLATFORM_N64
// How far into each slot the picture is taken, and an end frame past any
// animation's own - see lvTestAnimTick().
#define POSE_SHOT_AFTER 15
#define POSE_ENDFRAME 99999.0f
// Long enough for the longest animation the probe is pointed at, and a frame
// more: --test-anim-play takes a shot every level frame of the slot.
#define POSE_PLAY_SHOTS 70

// --test-anim-push: which way to shove the body while the animation plays.
// Whether a move reads right is a question about its travel as much as about
// its pose - a side roll's tilt is across the way it goes, and the same tilt on
// a forward shove is a different move - so a pose can be asked for one way and
// pushed another. The shove is the roll's own impulse, and it is applied in
// bondCalculateNewPosition() beside bondforcespeed's whatever the movement mode
// says, so no part of the roll itself is being pretended here.
#define POSE_PUSH_FWD 1
#define POSE_PUSH_BACK 2
#define POSE_PUSH_LEFT 3
#define POSE_PUSH_RIGHT 4

/**
 * --test-anim: our own body held in one animation at a time, and photographed.
 *
 * Some animations exist that the game never asks of a player. The four that
 * chrAvoid() picks between are a guard dodging something thrown at him, and
 * nothing else plays them, so there is otherwise no way to see one - and the
 * combat roll has to choose between them and the rolls it already uses.
 * (attach -ex 'call ...' by gdb cannot do it here either: ptrace_scope 1 lets a
 * process trace its own descendants, and a gate's gdb is a sibling of the run.)
 *
 * Each animation named on the command line is put on the body in turn, one slot
 * of g_PoseEach level frames each, with a screenshot part way through a slot.
 *
 * --test-anim-play plays each one instead, one screenshot per level frame, so
 * that the shots can be encoded into a film. A still says which way a body ends
 * up facing and little else; whether a hop goes forwards or backwards is in how
 * it leaves the ground, which only motion shows.
 *
 * Speed 0 freezes the pose. Moving the end frame past the animation's own is
 * what holds it there: chrIsOneShotAnimPlaying() decides a one shot still owns
 * the body from the animation number and that end frame, and while it says yes
 * playerChooseThirdPersonAnimation() leaves the animation and its speed exactly
 * as they were started (chraction.c, player.c). Without the end frame the
 * chooser takes the walk back on the next tick and the picture is of Bond
 * standing where a jump was.
 */
static void lvTestAnimTick(void)
{
	struct player *player = g_Vars.players[g_Vars.currentplayernum];
	struct chrdata *chr;
	s32 slot;
	s32 animnum;
	s32 startframe;
	s32 start;
	f32 speed;

	if (g_NumPoseAnims <= 0 || player == NULL || player->prop == NULL
			|| player->prop->chr == NULL || player->prop->chr->model == NULL) {
		return;
	}

	chr = player->prop->chr;

	// The body this poses is the one the run draws, and solo play only builds
	// one because it means to look at it - so the view is asked for well before
	// the first pose rather than on the frame of it.
	if (g_Vars.lvframenum == 30) {
		player->thirdperson = true;
	}

	// Which way to look. The camera sits behind the body, and an arena spawn can
	// have its back to a wall, which clamps the camera to a few units and leaves
	// the picture inside Bond's coat.
	if (g_PoseFace > -900.f && g_Vars.lvframenum >= 30) {
		player->vv_theta = g_PoseFace;
	}

	if (g_Vars.lvframenum < g_PoseAtFrame) {
		return;
	}

	slot = (g_Vars.lvframenum - g_PoseAtFrame) / g_PoseEach;

	if (slot >= g_NumPoseAnims) {
		return;
	}

	s32 intoSlot = (g_Vars.lvframenum - g_PoseAtFrame) % g_PoseEach;

	if (intoSlot != 0) {
		if (g_PosePlay) {
			// One shot per level frame. --fixed-step makes that one shot per frame
			// of the animation, so the shots play back as a film of the move: the
			// log line below says the animation's own frame number beside each.
			if (intoSlot < POSE_PLAY_SHOTS) {
				sysLogPrintf(LOG_NOTE, "test-anim: playshot %#x frame %.0f of %d at x %.0f z %.0f",
						g_PoseAnims[slot], modelGetCurAnimFrame(chr->model),
						animGetNumFrames(g_PoseAnims[slot]), chr->prop->pos.x, chr->prop->pos.z);

				screenshotRequest();
			}
		} else if (intoSlot == POSE_SHOT_AFTER) {
			if (player->isdead) {
				sysLogPrintf(LOG_WARNING, "test-anim: player %d is dead; this shot is not the pose",
						g_Vars.currentplayernum);
			}

			sysLogPrintf(LOG_NOTE, "test-anim: shot at %#x: body %d frame %.0f, third person %d, dist %.0f",
					chr->oneshotanim, chr->bodynum, modelGetCurAnimFrame(chr->model),
					playerIsThirdPerson(player), player->thirdpersondist);

			screenshotRequest();
		}

		return;
	}

	animnum = g_PoseAnims[slot];

	// Where each slot starts and how fast it runs. One value on the command line
	// is every slot; a slot the list does not reach starts at the top at 1x.
	startframe = g_NumPoseFrames > 1 ? g_PoseFrames[slot] : g_PoseFrame;
	speed = g_NumPoseSpeeds > 1 ? g_PoseSpeeds[slot] : g_PoseSpeed;

	if (g_PosePlay) {
		chr->oneshotanim = animnum;
		modelSetAnimation(chr->model, animnum, 0, (f32)(startframe >= 0 ? startframe : 0), speed, 0.0f);

		if (g_PosePush != 0) {
			struct coord *look = &player->bond2.unk00;
			struct coord pushdir;

			// bond2's flat look direction, and its right hand: the same basis
			// bwalkTryRoll() writes its push out of.
			switch (g_PosePush) {
			case POSE_PUSH_FWD:
				pushdir.x = look->x;
				pushdir.z = look->z;
				break;
			case POSE_PUSH_BACK:
				pushdir.x = -look->x;
				pushdir.z = -look->z;
				break;
			case POSE_PUSH_LEFT:
				pushdir.x = look->z;
				pushdir.z = -look->x;
				break;
			default:
				pushdir.x = -look->z;
				pushdir.z = look->x;
				break;
			}

			player->rollspeed.x = pushdir.x * ROLL_IMPULSE;
			player->rollspeed.z = pushdir.z * ROLL_IMPULSE;
		}

		sysLogPrintf(LOG_NOTE, "test-anim: body %d head %d playing animation %#x of %d frames from %d at %.2fx, push %d, at level frame %d",
				chr->bodynum, chr->headnum, animnum, animGetNumFrames(animnum),
				startframe >= 0 ? startframe : 0, speed, g_PosePush, g_Vars.lvframenum);

		return;
	}

	start = startframe >= 0 ? startframe : animGetNumFrames(animnum) / 3;

	chr->oneshotanim = animnum;
	modelSetAnimation(chr->model, animnum, 0, start, 0.0f, 0.0f);

	if (chr->model->anim) {
		chr->model->anim->endframe = POSE_ENDFRAME;
	}

	sysLogPrintf(LOG_NOTE, "test-anim: body %d head %d held in animation %#x frame %d of %d at level frame %d",
			chr->bodynum, chr->headnum, animnum, start, animGetNumFrames(animnum), g_Vars.lvframenum);
}
#endif

#ifndef PLATFORM_N64
// --test-dodge: the stick's own units - a keyboard key arrives as forty-two and
// a stick has five units taken off it by the deadzone - and the room a scenario
// gets. ROLL_COOLDOWN is sixty, so a scenario of its own is a hundred and twenty,
// and the stance is read at sixty, which is past ROLL_BUSY lifting.
#define DODGE_TEST_STICK 42.f
#define DODGE_TEST_STEP 120
#define DODGE_TEST_START 300

// --test-sprint: one run, and the four things about it that were wrong. The
// frames are the test: the arm takes the reload's sixteen ticks down and twenty
// three back up, and the lockout is a second, so a step that read the gun too
// early would report a lockout that was really an animation.
#define SPRINT_TEST_START 300
#define SPRINT_TEST_PULL 30
#define SPRINT_TEST_DURING 40
#define SPRINT_TEST_RISE 70
#define SPRINT_TEST_FREE 95
#define SPRINT_TEST_SWITCH 108

/**
 * --test-sprint: a run, a trigger pulled inside it, and a switch asked for
 * during one.
 *
 * What is pinned is what was reported broken: the first press runs (the first
 * version's own gate ended the run in the same frame, because putting the gun
 * away was a weapon switch and a weapon switch ends a run), the weapon is the
 * same weapon before, during and after (it was switched out for unarmed, which
 * turned a trigger into a punch and the HUD into a fist), the arm is down while
 * the run is up, and a trigger asked of a locked-out gun is refused - and
 * accepted once the lockout is spent, because a gate that never lets go is the
 * same bug wearing a beard.
 */
static void lvTestSprintTick(void)
{
	struct player *player = g_Vars.players[g_Vars.currentplayernum];
	struct hand *hand;
	s32 into;
	s32 fired;

	if (!g_TestSprint || player == NULL) {
		return;
	}

	hand = &player->hands[HAND_RIGHT];
	into = g_Vars.lvframenum - SPRINT_TEST_START;

	if (into < 0) {
		return;
	}

	if (into == 0) {
		if (player->gunctrl.weaponnum <= WEAPON_UNARMED) {
			sysLogPrintf(LOG_NOTE, "sprinttest: no gun in hand at frame %d - the arena interfered",
					g_Vars.lvframenum);
		}

		bmoveTestSprint(0);
		sysLogPrintf(LOG_NOTE, "sprinttest: start: sprinting %d weapon %d (dead %d mode %d)",
				player->sprinting, player->gunctrl.weaponnum, player->isdead,
				player->bondmovemode);
	} else if (into == 20) {
		sysLogPrintf(LOG_NOTE, "sprinttest: during: sprinting %d arm %d drop %.1f weapon %d",
				player->sprinting, hand->useposrot, hand->posrotmtx.m[3][1],
				player->gunctrl.weaponnum);
	} else if (into == SPRINT_TEST_PULL) {
		fired = bmoveTestSprint(2);
		sysLogPrintf(LOG_NOTE, "sprinttest: pull: fired %d sprinting %d weapon %d",
				fired, player->sprinting, player->gunctrl.weaponnum);
	} else if (into == SPRINT_TEST_DURING) {
		fired = bmoveTestSprint(2);
		sysLogPrintf(LOG_NOTE, "sprinttest: lockout: fired %d sprinting %d weapon %d",
				fired, player->sprinting, player->gunctrl.weaponnum);
	} else if (into == SPRINT_TEST_RISE) {
		sysLogPrintf(LOG_NOTE, "sprinttest: rising: sprinting %d arm %d drop %.1f weapon %d",
				player->sprinting, hand->useposrot, hand->posrotmtx.m[3][1],
				player->gunctrl.weaponnum);
	} else if (into == SPRINT_TEST_FREE) {
		fired = bmoveTestSprint(2);
		sysLogPrintf(LOG_NOTE, "sprinttest: free: fired %d weapon %d", fired,
				player->gunctrl.weaponnum);
	} else if (into == SPRINT_TEST_SWITCH) {
		bmoveTestSprint(0);
		bmoveTestSprint(3);
	} else if (into == SPRINT_TEST_SWITCH + 2) {
		sysLogPrintf(LOG_NOTE, "sprinttest: switch: sprinting %d weapon %d",
				player->sprinting, player->gunctrl.weaponnum);
		bmoveTestSprint(4);
	}
}

// --test-dodge: one gesture, and what it was made of.
struct dodgetestcase {
	f32 forwards;
	f32 sideways;
	s32 twotaps;
	const char *name;
};

/**
 * --test-dodge: the gesture put through without a hand on a pad.
 *
 * Nothing in the joystick layer takes a fake press, so the taps are made by
 * calling the gesture's own entry point with the button a real press would have
 * carried, on a movedata carrying nothing but the stick. What is left out is the
 * physical press and the physical stick; what is put through is the pairing of
 * the two taps, the window between them, the cooldown, which way the dodge goes
 * and which move it plays - all of it the code a player gets.
 *
 * What cannot be reached this way is the stance a dodge ends in when the button
 * is still held at the end: that is read off the real buttons, so that half of
 * the rule is a hand on a pad. The released half is here, weakly, because in
 * hold-to-crouch the button drives the stance anyway.
 *
 * Each scenario clears the roll's own records first: a roll may not be thrown
 * inside ROLL_COOLDOWN of the last, and DODGE_TEST_STEP is what keeps the
 * scenarios from leaning on each other.
 *
 * The body's position and its height above the ground go in the log because a
 * `falling 1` comes in two kinds that look identical in the shove numbers and
 * are not: one has a different position, which is something having moved the
 * body, and one has the same position and a ground line that answered
 * differently, which is a collision test asked a different question. Only the
 * first is the dodge's doing.
 */
static void lvTestDodgeTick(void)
{
	static const struct dodgetestcase cases[] = {
		{ DODGE_TEST_STICK, 0.f, 1, "forward" },
		{ -DODGE_TEST_STICK, 0.f, 1, "back" },
		{ 0.f, DODGE_TEST_STICK, 1, "right" },
		{ 0.f, -DODGE_TEST_STICK, 1, "left" },
		{ DODGE_TEST_STICK, DODGE_TEST_STICK, 1, "forward-right" },
		{ -DODGE_TEST_STICK, -DODGE_TEST_STICK, 1, "back-left" },
		{ 0.f, 0.f, 1, "two-taps-no-direction" },
		{ DODGE_TEST_STICK, 0.f, 0, "one-tap-only" },
	};
	struct player *player = g_Vars.players[g_Vars.currentplayernum];
	static struct coord s_start;
	const struct dodgetestcase *test;
	struct coord pos = { 0.f, 0.f, 0.f };
	s32 which;
	s32 into;

	if (!g_TestDodge || player == NULL) {
		return;
	}

	which = (g_Vars.lvframenum - DODGE_TEST_START) / DODGE_TEST_STEP;
	into = (g_Vars.lvframenum - DODGE_TEST_START) % DODGE_TEST_STEP;

	if (which < 0 || which >= (s32)ARRAYCOUNT(cases)) {
		return;
	}

	test = &cases[which];

	if (into == 0) {
		// The body has to be one the animation chooser is driving before it will
		// take a one shot at all (chrIsThirdPersonBody), which for our own body
		// means third person - the same reason the roll's animation is asked for
		// and not waited on. Every other player in a match is a driven body, which
		// is who sees these moves for real.
		player->thirdperson = true;

		player->rolltime60 = 0;
		player->rollspeed.x = 0;
		player->rollspeed.y = 0;
		player->rollspeed.z = 0;
		player->crouchtapbutton = 0;
		player->crouchtap60 = 0;
		player->dodgesettlepending = false;

		if (player->prop != NULL) {
			s_start = player->prop->pos;
		}
	}

	if (player->prop != NULL) {
		pos = player->prop->pos;
	}

	if (into == 0 || (into == 8 && test->twotaps)) {
		struct movedata md;

		bmoveResetMoveData(&md);
		md.analogwalk = test->forwards;
		md.analogstrafe = test->sideways;

		bmoveDodgeTap(BUTTON_FULL_CROUCH, &md);
	}

	if (into == 12) {
		struct coord *look = &player->bond2.unk00;
		f32 push = sqrtf(player->rollspeed.x * player->rollspeed.x
					+ player->rollspeed.z * player->rollspeed.z);
		f32 along = 0.f;
		f32 aside = 0.f;

		if (push > 0.f) {
			along = (player->rollspeed.x * look->x + player->rollspeed.z * look->z) / push;
			aside = (player->rollspeed.z * look->x - player->rollspeed.x * look->z) / push;
		}

		sysLogPrintf(LOG_NOTE,
				"dodgetest: %s: along %.2f aside %.2f push %.2f anim %#x rolling %d blocked %d (dead %d falling %d mode %d) pos (%.1f %.1f %.1f) above %.1f",
				test->name, along, aside, push,
				player->prop != NULL && player->prop->chr != NULL
					? modelGetAnimNum(player->prop->chr->model) : 0,
				bwalkIsRolling(), push <= 0.f, player->isdead, player->isfalling,
				player->bondmovemode, pos.x, pos.y, pos.z,
				player->vv_manground - player->vv_ground);
	} else if (into == 60) {
		sysLogPrintf(LOG_NOTE,
				"dodgetest: %s: after: stance %d rolling %d moved %.2f (dx %.1f dy %.1f dz %.1f)"
				" above %.1f falling %d",
				test->name, player->crouchpos, bwalkIsRolling(),
				sqrtf((pos.x - s_start.x) * (pos.x - s_start.x)
						+ (pos.z - s_start.z) * (pos.z - s_start.z)),
				pos.x - s_start.x, pos.y - s_start.y, pos.z - s_start.z,
				player->vv_manground - player->vv_ground, player->isfalling);
	}
}
#endif

void lvTick(void)
{
#ifndef PLATFORM_N64
	hdPreloadTick();

	// a Perfect Dark mod entered or left from the Perfect Menu: the sound
	// drains, then the Institute reloads (modmode.c); idle otherwise
	{
		extern void modModeTick(void);
		modModeTick();
	}

	// A census a few seconds in, for the log: the chrs a stage has once its
	// intro AI has run, which is where a mod's guards come from when its
	// setup lists none (GE-X spawns them).
	{
		extern s32 g_ChrSpawnTrace;
		extern s32 sysArgCheck(const char *arg);
		extern void chraiTraceInit(void);
		if (g_ChrSpawnTrace < 0) {
			g_ChrSpawnTrace = sysArgCheck("--chr-trace");
		}
		// --ai-trace: every command the AI runs, for the level's first frames
		chraiTraceInit();
	}
	if (g_Vars.lvframenum == 300) {
		extern const char *sysArgGetString(const char *arg);
		extern void texpackDumpTextureNums(const char *list);
		const char *dump = sysArgGetString("--dump-texture");
		if (dump) {
			texpackDumpTextureNums(dump);
		}
	}
	if ((g_Vars.lvframenum == 300 || (g_Vars.lvframenum % 1200 == 0 && g_Vars.lvframenum > 0)) && g_ChrSlots) {
		extern void sysLogPrintf(s32 level, const char *fmt, ...);
		s32 n = 0;
		for (s32 i = 0; i < g_NumChrSlots; i++) {
			if (g_ChrSlots[i].prop) {
				n++;
			}
		}
		sysLogPrintf(0, "lv: %d chrs with a prop at frame %d of %d slots", n, g_Vars.lvframenum, g_NumChrSlots);
	}
#endif
	s32 j;
	s32 i;

#ifndef PLATFORM_N64
	// A converted GoldenEye mission that has said it is over: the next button
	// press fades the screen out and leaves (gexplus.c)
	gexPlusMissionExitTick();

	// and GE Plus's Cinema, which is a mission's stage with its own opening
	// camera shots played on it and no player in it (gecinema.c)
	gecinemaTick();

	// and the credits' roll, on Cuba (gecredits.c)
	gecreditsTick();
#endif

	lvCheckPauseStateChanged();

#if VERSION >= VERSION_NTSC_1_0
	if (g_Vars.pakstocheck) {
		paksTick();
	}
#endif

	if (g_Vars.joydisableframestogo > 0) {
		g_Vars.joydisableframestogo--;
	} else if (g_Vars.joydisableframestogo == 0) {
#if VERSION >= VERSION_NTSC_1_0
		joyUnlockCyclicPolling();
#else
		if (!joyIsCyclicPollingEnabled()) {
			joyEnableCyclicPolling(3278, "lv.c");
		}
#endif

		if (g_Vars.stagenum == STAGE_TITLE
				|| g_Vars.stagenum == STAGE_BOOTPAKMENU
				|| g_Vars.stagenum == STAGE_CREDITS
				|| g_Vars.stagenum == STAGE_4MBMENU) {
			g_Vars.paksneededforgame = 0;
		} else {
			g_Vars.paksneededforgame = 0x1f;
			pakEnableRumbleForAllPlayers();
		}

		g_Vars.joydisableframestogo = -1;
	}

	if (IS4MB()) {
		vmPrintStatsIfEnabled();
	}

	for (j = 0; j < PLAYERCOUNT(); j++) {
		g_Vars.players[j]->hands[HAND_LEFT].hasdotinfo = false;
		g_Vars.players[j]->hands[HAND_RIGHT].hasdotinfo = false;
	}

#ifndef PLATFORM_N64
	// netplay: no level ticks until every machine has loaded, as paused (H7)
	if (g_NetMode != NETMODE_NONE && netStageBarrierHold()) { g_Vars.lvupdate240 = 0; } else
#endif
	if (lvIsPaused()) {
		g_Vars.lvupdate240 = 0;
	} else if (mpIsPaused()) {
		g_Vars.lvupdate240 = 0;

		for (j = 0; j < PLAYERCOUNT(); j++) {
			g_Vars.players[j]->joybutinhibit = 0xffffefff;
		}
	} else {
		s32 slowmo = lvGetSlowMotionType();
		g_Vars.lvupdate240 = g_Vars.diffframe240;

		if (slowmo == SLOWMOTION_ON) {
			if (g_Vars.speedpillon == false || g_Vars.in_cutscene) {
				if (g_Vars.lvupdate240 > LV_SLOMO_TICK_CAP) {
					g_Vars.lvupdate240 = LV_SLOMO_TICK_RATE;
				}
			}
		} else if (slowmo == SLOWMOTION_SMART) {
			// Smart slow motion - activates if an enemy chr is nearby
			if (g_Vars.speedpillon == false || g_Vars.in_cutscene) {
				if (g_Vars.mplayerisrunning) {
					bool foundnearbychr = false;
					s32 playernum;

					// Check if another player is in a nearby room
					for (playernum = 0; playernum < PLAYERCOUNT() && !foundnearbychr; playernum++) {
						if (g_Vars.players[playernum]->isdead == false) {
							RoomNum *rooms = g_Vars.players[playernum]->prop->rooms;
							s32 r;

							for (r = 0; rooms[r] != -1 && !foundnearbychr; r++) {
								s32 otherplayernum;
								for (otherplayernum = 0; otherplayernum < PLAYERCOUNT(); otherplayernum++) {
									if (playernum != otherplayernum
											&& g_Vars.players[otherplayernum]->isdead == false
											&& bgRoomIsOnPlayerScreen(rooms[r], otherplayernum)) {
										foundnearbychr = true;
									}
								}
							}
						}
					}

					if (foundnearbychr) {
						if (g_Vars.lvupdate240 > LV_SLOMO_TICK_CAP) {
							g_Vars.lvupdate240 = LV_SLOMO_TICK_RATE;
						}
					} else {
						if (g_Vars.lvupdate240 > TICKS(8)) {
							g_Vars.lvupdate240 = TICKS(8);
						}
					}
				} else {
					if (g_Vars.lvupdate240 > LV_SLOMO_TICK_CAP) {
						g_Vars.lvupdate240 = LV_SLOMO_TICK_RATE;
					}
				}
			}
		} else {
			// Slow motion settings are off
			if (g_Vars.speedpillon && g_Vars.in_cutscene == false) {
				if (g_Vars.lvupdate240 > LV_SLOMO_TICK_CAP) {
					g_Vars.lvupdate240 = LV_SLOMO_TICK_RATE;
				}
			}
		}
	}

#ifndef PLATFORM_N64
	// netplay: slow motion and pause are the host's to decide - while the
	// match runs. A match that ended here (GAMEOVER, mpEndMatch) freezes the
	// stage clock on every machine alike: the client's override must not pull
	// lvupdate240 back up to the tick rate, or the end screen's Game Time
	// keeps counting on the clients while the host's stands still.
	if (g_NetPass >= NETPASS_TICK) {
		if (g_NetMode == NETMODE_CLIENT) {
			if (!mpIsPaused()) g_Vars.lvupdate240 = netClientLvupdate240();
		} else netHostSetLvupdate240(g_Vars.lvupdate240);
	}
#endif

	g_Vars.lvupdate60 = g_Vars.lvupdate240 + g_Vars.lvupdate240rem;
	g_Vars.lvupdate240rem = g_Vars.lvupdate60 & 3;
	g_Vars.lvupdate60 >>= 2;

	if (g_Vars.lvupdate240 > 0) {
		g_Vars.lvframenum++;

#ifndef PLATFORM_N64
		// --screenshot-frame: the same picture out of two runs, which a key
		// pressed by the clock cannot give when one of them draws more
		if (g_ShotFrame > 0 && g_Vars.lvframenum == g_ShotFrame) {
			sysLogPrintf(LOG_NOTE, "screenshot-frame %d reached", g_ShotFrame);
			screenshotRequest();
		}

		// --state-hash: the state as this frame starts, before anything of
		// it has run (statehash.c)
		stateHashTick();

		// --alarm-at: the alarm raised on a level frame, as if a guard had
		// reached a panel, for a run nobody is playing
		if (g_AlarmAtFrame > 0 && g_Vars.lvframenum == g_AlarmAtFrame) {
			sysLogPrintf(LOG_NOTE, "alarm-at %d: raising the alarm", g_AlarmAtFrame);
			alarmActivate();
		}

		// --test-anim: our own body held in each named animation in turn, with
		// a screenshot of each (lvTestAnimTick)
		lvTestAnimTick();

		// --test-dodge: the crouch double tap put through every direction, and
		// what came out of each (lvTestDodgeTick)
		lvTestDodgeTick();
		lvTestSprintTick();

		// --exit-frame: a measured run ends on a level frame, not a clock
		if (g_ExitFrame > 0 && g_Vars.lvframenum >= g_ExitFrame) {
			sysLogPrintf(LOG_NOTE, "exit-frame %d reached", g_ExitFrame);
			exit(0);
		}

		// --lang-audit: every translated string measured in the fonts
		// loaded now, and out (lang.c)
		if (g_Vars.lvframenum == 10 && langAuditRequested()) {
			langAudit();
			exit(0);
		}
#endif
	}

	g_Vars.lvupdate60f = g_Vars.lvupdate240 * 0.25f;
	g_Vars.lvframe60 += g_Vars.lvupdate60;
	g_Vars.lvframe240 += g_Vars.lvupdate240;
	g_Vars.lvupdate60frealprev = g_Vars.lvupdate60freal;
	g_Vars.lvupdate60freal = PALUPF(g_Vars.lvupdate60f);

#ifndef PLATFORM_N64
	// GE Plus: GoldenEye's water moves with the level's clock (gewater.c)
	geWaterTick();
#endif

	bgunTickBoost();
	hudmsgsTick();

	if ((joyGetButtonsPressedThisFrame(0, 0xffffffff) != 0
				|| joyGetStickX(0) > 10
				|| joyGetStickX(0) < -10
				|| joyGetStickY(0) > 10
				|| joyGetStickY(0) < -10
				|| joyGetButtonsPressedThisFrame(1, 0xffffffff) != 0
				|| joyGetStickX(1) > 10
				|| joyGetStickX(1) < -10
				|| joyGetStickY(1) > 10
				|| joyGetStickY(1) < -10
				|| joyGetButtonsPressedThisFrame(2, 0xffffffff) != 0
				|| joyGetStickX(2) > 10
				|| joyGetStickX(2) < -10
				|| joyGetStickY(2) > 10
				|| joyGetStickY(2) < -10
				|| joyGetButtonsPressedThisFrame(3, 0xffffffff) != 0
				|| joyGetStickX(3) > 10
				|| joyGetStickX(3) < -10
				|| joyGetStickY(3) > 10
				|| joyGetStickY(3) < -10) && g_IsTitleDemo) {
		if (g_Vars.stagenum != STAGE_TITLE) {
			titleSetNextMode(TITLEMODE_SKIP);
			mainChangeToStage(STAGE_TITLE);
		}

		g_IsTitleDemo = false;
	}

	if (STAGE_IS_LEVEL(g_Vars.stagenum) && !g_IsTitleDemo && !g_Vars.in_cutscene) {
		if (joyGetButtons(0, 0xffffffff) == 0
				&& joyGetStickX(0) < 10
				&& joyGetStickX(0) > -10
				&& joyGetStickY(0) < 10
				&& joyGetStickY(0) > -10
				&& joyGetButtons(1, 0xffffffff) == 0
				&& joyGetStickX(1) < 10
				&& joyGetStickX(1) > -10
				&& joyGetStickY(1) < 10
				&& joyGetStickY(1) > -10
				&& joyGetButtons(2, 0xffffffff) == 0
				&& joyGetStickX(2) < 10
				&& joyGetStickX(2) > -10
				&& joyGetStickY(2) < 10
				&& joyGetStickY(2) > -10
				&& joyGetButtons(3, 0xffffffff) == 0
				&& joyGetStickX(3) < 10
				&& joyGetStickX(3) > -10
				&& joyGetStickY(3) < 10
				&& joyGetStickY(3) > -10) {
			g_TitleIdleTime60 += g_Vars.diffframe60;
		} else {
			g_TitleIdleTime60 = 0;
		}
	} else {
		g_TitleIdleTime60 = 0;
	}

	g_NumReasonsToEndMpMatch = 0;

	// Handle MP match ending
	if (g_Vars.normmplayerisrunning && STAGE_IS_LEVEL(g_Vars.stagenum)) {
		// Close Encounters runs its own per-round clock in the scenario; the engine's
		// match limit would end the whole match at the first round timeout.
		if (g_MpTimeLimit60 > 0 && g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS && g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
			s32 elapsed = g_StageTimeElapsed60;
			s32 nexttime = g_Vars.lvupdate60 + g_StageTimeElapsed60;
			s32 warntime = TICKS(g_MpTimeLimit60) - TICKS(3600);

			// Show HUD message at one minute remaining
			if (elapsed < warntime && nexttime >= warntime) {
				s32 i;

				for (i = 0; i < PLAYERCOUNT(); i++) {
					setCurrentPlayerNum(i);
					hudmsgCreate(langGet(L_MISC_068), HUDMSGTYPE_DEFAULT); // "One minute left."
				}
			}

			if (elapsed < TICKS(g_MpTimeLimit60) && nexttime >= TICKS(g_MpTimeLimit60)) {
				// Match is ending due to time limit reached
				// (netplay: a client never ends one on its own clock, H8)
#ifndef PLATFORM_N64
				if (!netIsClient())
#endif
				mainEndStage();
			}

			// Sound alarm at 10 seconds remaining
			if (nexttime >= TICKS(g_MpTimeLimit60) - TICKS(600)
					&& g_MiscAudioHandle == NULL
					&& !lvIsPaused()
					&& nexttime < TICKS(g_MpTimeLimit60)) {
				snd00010718(&g_MiscAudioHandle, 0, AL_VOL_FULL, AL_PAN_CENTER, SFX_ALARM_DEFAULT, 1, 1, -1, true);
			}
		}

		if (g_Vars.lvupdate240 != 0) {
			s32 numdying = 0;

			// A seat nobody plays (an open seat on a host) is dead and hidden
			// for the match: it never finishes a death animation, and it is
			// nothing to wait for - the match's own end rule (LMS's lives left,
			// Close Encounters' rounds) is what ends it.
			for (i = 0; i < PLAYERCOUNT(); i++) {
#ifndef PLATFORM_N64
				if (netPlayerOutOfPlay(i)) {
					continue;
				}
#endif

				if (g_Vars.players[i]->isdead) {
					if (g_Vars.players[i]->redbloodfinished == false
							|| g_Vars.players[i]->deathanimfinished == false
							|| g_Vars.players[i]->colourfadetimemax60 >= 0) {
						numdying++;
					}
				}
			}

			for (i = 0; i < g_MpNumChrs; i++) {
#ifndef PLATFORM_N64
				if (i < PLAYERCOUNT() && netPlayerOutOfPlay(i)) {
					continue;
				}
#endif

				if (g_MpAllChrPtrs[i]->actiontype == ACT_DIE) {
					numdying++;
				}
			}

			// One Shall Stand...'s score is remaining lives, and Gun
			// Game's is ladder progress, so a score limit has no meaning there;
			// their own match-over rules end the match.
			if (g_MpScoreLimit > 0 && g_MpSetup.scenario != MPSCENARIO_LASTMANSTANDING && g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS && g_MpSetup.scenario != MPSCENARIO_GUNGAME && g_MpSetup.scenario != MPSCENARIO_ATTRITION && g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
				struct ranking rankings[MAX_MPCHRS];
				s32 count = mpGetPlayerRankings(rankings);

				for (i = 0; i < count; i++) {
					if (rankings[i].score >= g_MpScoreLimit) {
						g_NumReasonsToEndMpMatch++;
					}
				}
			}

			if (g_MpTeamScoreLimit > 0 && g_MpSetup.scenario != MPSCENARIO_LASTMANSTANDING && g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS && g_MpSetup.scenario != MPSCENARIO_GUNGAME && g_MpSetup.scenario != MPSCENARIO_ATTRITION && g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
				struct ranking rankings[MAX_MPCHRS];
				s32 count = mpGetTeamRankings(rankings);

				for (i = 0; i < count; i++) {
					if (rankings[i].score >= g_MpTeamScoreLimit) {
						g_NumReasonsToEndMpMatch++;
					}
				}
			}

#ifndef PLATFORM_N64
			// You Only Live Twice (GE Plus): one chr with a life left
			if (gexPlusMatchOver()) {
				g_NumReasonsToEndMpMatch++;
			}

			// One Shall Stand...: end as soon as one chr still has a life.
			if (lmsMatchOver()) {
				g_NumReasonsToEndMpMatch++;
			}

			// Attrition: end as soon as one team still has a member in.
			if (attritionMatchOver()) {
				g_NumReasonsToEndMpMatch++;
			}

			// Close Encounters: the match ends once the last round is over.
			if (closeEncountersMatchOver()) {
				g_NumReasonsToEndMpMatch++;
			}

			// Gun Game: the match ends when the winning punch lands.
			if (gungameMatchOver()) {
				g_NumReasonsToEndMpMatch++;
			}

			// CounterStrike: the match ends at a round majority.
			if (counterStrikeMatchOver()) {
				g_NumReasonsToEndMpMatch++;
			}
#endif

			if (g_NumReasonsToEndMpMatch > 0) {
				// Normally the match end waits for every death animation to
				// finish. numdying counts all chrs in ACT_DIE, not just
				// players, so with a large simulant count there is almost
				// always at least one dying and the match would never end.
				// That also strands dead players, because a nonzero
				// g_NumReasonsToEndMpMatch blocks respawning in playerTick.
				// Wait for the animations, but not indefinitely.
				if (numdying == 0 || g_MpEndMatchDelay60 >= TICKS(180)) {
#ifndef PLATFORM_N64
					// netplay: the host's MATCH_END ends a client's (H8)
					if (!netIsClient())
#endif
					mainEndStage();
				} else {
					g_MpEndMatchDelay60 += g_Vars.lvupdate60;
				}
			} else {
				g_MpEndMatchDelay60 = 0;
			}
		}
	}

	g_StageTimeElapsed60 += g_Vars.lvupdate60;
	g_StageTimeElapsed1f = g_StageTimeElapsed60 / TICKS(60.0f);

	viSetUseZBuf(true);

	if (g_Vars.stagenum == STAGE_TEST_OLD) {
		titleTickOld();
		musicTick();
	}

	if (g_Vars.stagenum == STAGE_TITLE) {
		titleTick();
		langTick();
		musicTick();
	} else if (g_Vars.stagenum == STAGE_BOOTPAKMENU) {
		setCurrentPlayerNum(0);
#if VERSION >= VERSION_PAL_BETA
		playerConfigureVi();
#endif
		menuTick();
		musicTick();
		langTick();
		pakExecuteDebugOperations();
	} else if (g_Vars.stagenum == STAGE_4MBMENU) {
		menuTick();
		musicTick();
		langTick();
		pakExecuteDebugOperations();
	} else if (g_Vars.stagenum == STAGE_CREDITS) {
		musicTick();
		langTick();
	} else {
		lvUpdateCutsceneTime();
		vtxstoreTick();
		lvUpdateSoloHandicaps();
		roomsTick();
		skyTick();
		casingsTick();
		shardsTick();
		sparksTick();
#ifndef PLATFORM_N64
		geHitPuffTick();
#endif
		wallhitsTick();
		splatsTick();

		if (g_WeatherActive) {
			weatherTick();
		}

		if (g_NbombsActive) {
			nbombsTick();
		}

		lvUpdateMiscSfx();
		sndTick();
		pakExecuteDebugOperations();
		lightingTick();
		modelmgrPrintCounts();
		boltbeamsTick();
		amTick();
#ifndef PLATFORM_N64
		// F3's Report a Problem dialog, pushed here rather than from the key's
		// own tick because a menu is game state.
		traceReportTick();
#endif
		menuTick();
		if (!NET_CLIENT) scenarioTick(); // netplay C13
		spartanshieldTickAll(); // host-authoritative, gated inside (spartanshield.c)

		if (!g_MainIsEndscreen) {
			propsTick();
		}

		musicTick();
		langTick();
		propsTickPadEffects();

		if (mainGetStageNum() == STAGE_CITRAINING) {
			struct trainingdata *trainingdata = dtGetData();

			if ((g_Vars.currentplayer->prop->rooms[0] < ROOM_DISH_HOLO1 || g_Vars.currentplayer->prop->rooms[0] > ROOM_DISH_HOLO4)
					&& g_Vars.currentplayer->prop->rooms[0] != ROOM_DISH_FIRINGRANGE
					&& (trainingdata == NULL || trainingdata->intraining == false)) {
				chrUnsetStageFlag(NULL, STAGEFLAG_CI_IN_TRAINING);
			}

			frTick();

			if (g_Vars.lvupdate240 != 0) {
				dtTick();
				htTick();
			}
		}
	}
}

const char var7f1b7738[] = "cutsceneframe: %d\n";
const char var7f1b774c[] = "pos:%s%s %.2f %.2f %.2f\n";
const char var7f1b7768[] = "";
const char var7f1b776c[] = "";

void lvTickPlayer(void)
{
	f32 xdiff;
	f32 zdiff;

	if (g_NetMode == NETMODE_SERVER) netPlayersOwnBegin(g_Vars.currentplayernum); // netplay: a client's own settings (camera, aiming...)

	if (var80075d64 == 2) {
		if (var80075d68 == 2) {
			playerTick(true);
		} else {
			playerTick(false);
		}
	}

	if (g_NetMode == NETMODE_SERVER) netPlayersOwnEnd();

#ifndef PLATFORM_N64
	// GE Plus's Cinema puts the camera where GoldenEye's own shot stands and
	// leaves the player's prop at the spawn, so it has to go after the tick
	// that builds the camera from the eye
	gecinemaCameraTick();
#endif

	xdiff = g_Vars.currentplayer->prop->pos.x - g_Vars.currentplayer->bondprevpos.x;
	zdiff = g_Vars.currentplayer->prop->pos.z - g_Vars.currentplayer->bondprevpos.z;

	g_Vars.currentplayerstats->distance += sqrtf(xdiff * xdiff + zdiff * zdiff);

	// Time cloaked. Like longestlife, cloaktime is a stock field the panel
	// read and nobody ever wrote (audited 2026-11-28). The Cloak Device is
	// a held gun, so held is cloaked; the RCP-120's own cloak rides
	// devicesactive. This pass runs once per player per tick, the host for
	// every seat, and protocol 40 carries the total to the clients like
	// the other counters.
	if (bgunGetWeaponNum(HAND_RIGHT) == WEAPON_CLOAKINGDEVICE
			|| bgunGetWeaponNum(HAND_LEFT) == WEAPON_CLOAKINGDEVICE
			|| (g_Vars.currentplayer->devicesactive & DEVICE_CLOAKRCP120) != 0) {
		g_Vars.currentplayerstats->cloaktime += g_Vars.lvupdate60;
	}
}

void lvStop(void)
{
	paksStop(true);

	if (g_MiscAudioHandle && sndGetState(g_MiscAudioHandle)) {
		audioStop(g_MiscAudioHandle);
	}

	if (STAGE_IS_LEVEL(g_Vars.stagenum)) {
		s32 bank = langGetLangBankIndexFromStagenum(g_Vars.stagenum);
		langClearBank(bank);
		stub0f015270();
	}

	chrmgrStop();
	explosionsStop();
	smokeStop();
	stub0f015400();
	stub0f015410();
	shardsStop();
	stub0f0153f0();
	propsStop();
	objsStop();
	weatherStop();
	objectivesStop();
	stub0f015260();
	bgunStop();
	psStop();
	musicStop();
	hudmsgsStop();

	if (STAGE_IS_LEVEL(g_Vars.stagenum)) {
		bgStop();
	}

#ifndef PLATFORM_N64
	simnavStageStop();
#endif

	func00033dd8();

	if (g_FileState == FILESTATE_CHANGINGAGENT) {
		menuPlaySound(MENUSOUND_EXPLOSION);
		g_FileState = FILESTATE_UNSELECTED;
	}

#if VERSION >= VERSION_NTSC_1_0
	menuStop();
#endif
}

void lvCheckPauseStateChanged(void)
{
	u32 paused = mpIsPaused();

	if (paused != var80084010) {
		if (paused) {
			pakDisableRumbleForAllPlayers();
		} else {
			pakEnableRumbleForAllPlayers();
		}
	}

	var80084010 = paused;
}

void lvSetPaused(bool paused)
{
	if (paused) {
		pakDisableRumbleForAllPlayers();
		snd0000fe20();
	} else {
		snd0000fe50();
		pakEnableRumbleForAllPlayers();
	}

	var80084014 = paused;
}

bool lvIsPaused(void)
{
	return var80084014;
}

s32 lvGetDifficulty(void)
{
	return g_Difficulty;
}

void lvSetDifficulty(s32 difficulty)
{
	if (difficulty < DIFF_A || difficulty > DIFF_PD) {
		difficulty = DIFF_A;
	}

	g_Difficulty = difficulty;
}

void lvSetMpTimeLimit60(u32 limit)
{
	g_MpTimeLimit60 = limit;
}

void lvSetMpScoreLimit(u32 limit)
{
	g_MpScoreLimit = limit;
}

void lvSetMpTeamScoreLimit(u32 limit)
{
	g_MpTeamScoreLimit = limit;
}

f32 lvGetStageTimeInSeconds(void)
{
	return g_StageTimeElapsed1f;
}

s32 lvGetStageTime60(void)
{
	return g_StageTimeElapsed60;
}

u32 func0f16ce04(u32 arg0)
{
	return arg0;
}
