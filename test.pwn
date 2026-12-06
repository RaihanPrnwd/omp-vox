#include <open.mp>
#include <sampvoice>
#include "include/omp_vox.inc"

static g_CbTalk = 0;
static g_CbRange = 0;
static g_CbFreq = 0;
static g_CbRadio = 0;
static g_CbCallStart = 0;
static g_CbCallEnd = 0;
static g_CbAdmin = 0;

public OnVoxTalk(playerid, bool:talking)
{
	#pragma unused playerid, talking
	g_CbTalk++;
	return 1;
}

public OnVoxRange(playerid, Float:range, VOX_MODE:mode)
{
	#pragma unused playerid, range, mode
	g_CbRange++;
	return 1;
}

public OnVoxFreq(playerid, Float:oldFreq, Float:newFreq)
{
	#pragma unused playerid, oldFreq, newFreq
	g_CbFreq++;
	return 1;
}

public OnVoxRadio(playerid, Float:freq, bool:talking)
{
	#pragma unused playerid, freq, talking
	g_CbRadio++;
	return 1;
}

public OnVoxCallStart(callerid, targetid)
{
	#pragma unused callerid, targetid
	g_CbCallStart++;
	return 1;
}

public OnVoxCallEnd(playerid, partnerid)
{
	#pragma unused playerid, partnerid
	g_CbCallEnd++;
	return 1;
}

public OnVoxAdmin(playerid, bool:talking)
{
	#pragma unused playerid, talking
	g_CbAdmin++;
	return 1;
}

static stock Assert(bool:cond, const msg[])
{
	if (!cond)
	{
		printf("[VOX FAIL] %s", msg);
		return 0;
	}
	return 1;
}

main()
{
	print("\n[omp_vox v2.0.0] Running self-check...");

	// Default range & keys
	Assert(Vox_GetDefaultRange() == 15.0, "default range == 15.0");
	Assert(Vox_SetDefaultRange(18.0), "set default range == 18.0");
	Assert(Vox_GetDefaultRange() == 18.0, "get default range == 18.0");
	Assert(Vox_GetKey(VOX_KEY_LOCAL) == VOX_DEFAULT_LOCAL_KEY, "default local key");
	Assert(Vox_GetKey(VOX_KEY_RADIO) == VOX_DEFAULT_RADIO_KEY, "default radio key");
	Assert(Vox_GetKey(VOX_KEY_ADMIN) == VOX_DEFAULT_ADMIN_KEY, "default admin key");
	Assert(Vox_SetKey(VOX_KEY_LOCAL, 0x58), "rebind local key");
	Assert(Vox_GetKey(VOX_KEY_LOCAL) == 0x58, "local key updated");

	// Mode names
	new mName[16];
	Assert(Vox_GetModeName(VOX_MODE_WHISPER, mName) == 1 && strcmp(mName, "Whisper") == 0, "mode name whisper");
	Assert(Vox_GetModeName(VOX_MODE_MEGAPHONE, mName) == 1 && strcmp(mName, "Megaphone") == 0, "mode name megaphone");

	// Radio frequency lock & radio EQ toggle
	Assert(Vox_LockFreq(911.0, true), "lock freq 911.0");
	Assert(Vox_IsFreqLocked(911.0), "freq 911.0 is locked");
	Assert(Vox_CountFreq(911.0) == 0, "freq 911.0 listeners == 0");
	Assert(Vox_LockFreq(911.0, false), "unlock freq 911.0");
	Assert(!Vox_IsFreqLocked(911.0), "freq 911.0 unlocked");

	Assert(!Vox_HasRadioEffect(), "radio effect off initially");
	Assert(Vox_SetRadioEffect(true), "enable radio effect");
	Assert(Vox_HasRadioEffect(), "radio effect enabled");
	Assert(Vox_SetRadioEffect(false), "disable radio effect");

	// Lifecycle + v1.0 backwards-compat aliases compile cleanly
	Vox_InitPlayer(0);
	Vox_SetLocalVoiceEnabled(0, true);
	Vox_SetHTEnabled(0, true);
	Vox_SetHTFrequency(0, 101.5);
	Vox_SetAdminVoiceEnabled(0, true);
	Vox_CleanupPlayer(0);
	Vox_Shutdown();

	printf("[omp_vox v2.0.0] Self-check complete (cbs=%d,%d,%d,%d,%d,%d,%d).",
		g_CbTalk, g_CbRange, g_CbFreq, g_CbRadio, g_CbCallStart, g_CbCallEnd, g_CbAdmin);
}
