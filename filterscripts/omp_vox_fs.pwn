/**
 * ============================================================================
 * omp_vox_fs.pwn - Standalone Filterscript for omp-vox v2.0.0
 *
 * Maintainer: RaihanPrnwd
 * Repository: https://github.com/RaihanPrnwd/omp-vox
 * License: MIT
 *
 * Built-in Commands (zero external command processor required):
 *   Player:
 *     /vox              - Show voice help & current status
 *     /vmode            - Cycle voice range (Whisper -> Normal -> Shout)
 *     /radio            - Toggle radio (HT) power (PTT: Z)
 *     /freq <mhz>       - Tune radio frequency (e.g. /freq 101.5)
 *     /call <playerid>  - Start 1-on-1 voice call
 *     /hangup           - End current phone call
 *     /mutecall         - Mute/unmute your mic during a call
 *   RCON Admin:
 *     /avoice           - Toggle admin global voice permission (PTT: N)
 *     /vmute <playerid> - Server-wide voice mute/unmute a player
 *     /veffect          - Toggle walkie-talkie radio EQ audio filter
 * ============================================================================
 */

#define FILTERSCRIPT

#include <open.mp>
#include <sampvoice>

// Optional compile-time overrides
#define VOX_RANGE_WHISPER                   (4.0)
#define VOX_RANGE_NORMAL                    (15.0)
#define VOX_RANGE_SHOUT                     (35.0)
#define VOX_RANGE_MEGAPHONE                 (65.0)

#include <omp_vox>

#define VOX_MSG_INFO                        (0x33CCFFFF)
#define VOX_MSG_OK                          (0x44DD66FF)
#define VOX_MSG_WARN                        (0xFFAA33FF)
#define VOX_MSG_RADIO                       (0xFF9900FF)
#define VOX_MSG_ADMIN                       (0xFF4444FF)

// Cross-AMX remote bridges for gamemodes calling via CallRemoteFunction
forward VoxFS_SetLocal(playerid, bool:enable);
forward VoxFS_SetMode(playerid, mode);
forward VoxFS_SetRadio(playerid, bool:enable);
forward VoxFS_SetFreq(playerid, Float:freq);
forward VoxFS_Call(callerid, targetid, bool:keepLocal);
forward VoxFS_Hangup(playerid);
forward VoxFS_Mute(playerid, bool:mute);
forward VoxFS_SetAdmin(playerid, bool:enable);

public OnFilterScriptInit()
{
	print("============================================================");
	printf("  omp-vox Filterscript v%s loaded (by RaihanPrnwd)", VOX_VERSION);
	print("  Keys: [B] Local | [Z] Radio (HT) | [N] Admin Broadcast");
	print("============================================================");

	// Enable classic walkie-talkie EQ on radio channels by default
	Vox_SetRadioEffect(true);

	// Initialize already-connected players on hot-reload
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (IsPlayerConnected(i))
		{
			Vox_InitPlayer(i);
			Vox_SetLocal(i, true);
		}
	}
	return 1;
}

public OnFilterScriptExit()
{
	print("[omp-vox] Filterscript unloaded.");
	return 1;
}

public OnPlayerConnect(playerid)
{
	Vox_SetLocal(playerid, true);

	if (IsPlayerAdmin(playerid))
	{
		Vox_SetAdmin(playerid, true);
	}

	if (Vox_GetVersion(playerid) == 0)
	{
		SendClientMessage(playerid, VOX_MSG_WARN, "[Vox] SampVoice plugin not detected on your client.");
	}
	else if (!Vox_HasMic(playerid))
	{
		SendClientMessage(playerid, VOX_MSG_WARN, "[Vox] No microphone detected. You can still listen to players.");
	}
	else
	{
		SendClientMessage(playerid, VOX_MSG_INFO, "[Vox] Voice ready! Hold [B] to talk, type /vox for commands.");
	}
	return 1;
}

// ----------------------------------------------------------------------------
// Simplified v2.0 Callbacks
// ----------------------------------------------------------------------------

public OnVoxTalk(playerid, bool:talking)
{
	#pragma unused playerid, talking
	return 1;
}

public OnVoxRange(playerid, Float:range, VOX_MODE:mode)
{
	new modeName[16], msg[80];
	Vox_GetModeName(mode, modeName, sizeof(modeName));
	format(msg, sizeof(msg), "[Vox] Voice mode: %s (%.1fm)", modeName, range);
	SendClientMessage(playerid, VOX_MSG_INFO, msg);
	return 1;
}

public OnVoxFreq(playerid, Float:oldFreq, Float:newFreq)
{
	#pragma unused oldFreq
	new msg[80];
	if (newFreq > 0.0)
	{
		format(msg, sizeof(msg), "[Radio] Tuned to %.1f MHz (%d listener(s)). Hold [Z] to talk.", newFreq, Vox_CountFreq(newFreq));
	}
	else
	{
		format(msg, sizeof(msg), "[Radio] Disconnected from radio frequency.");
	}
	SendClientMessage(playerid, VOX_MSG_RADIO, msg);
	return 1;
}

public OnVoxRadio(playerid, Float:freq, bool:talking)
{
	#pragma unused playerid, freq, talking
	return 1;
}

public OnVoxCallStart(callerid, targetid)
{
	new nameA[MAX_PLAYER_NAME], nameB[MAX_PLAYER_NAME], msg[96];
	GetPlayerName(callerid, nameA, sizeof(nameA));
	GetPlayerName(targetid, nameB, sizeof(nameB));

	format(msg, sizeof(msg), "[Phone] Connected with %s (%d). Type /hangup to end.", nameB, targetid);
	SendClientMessage(callerid, VOX_MSG_OK, msg);

	format(msg, sizeof(msg), "[Phone] Connected with %s (%d). Type /hangup to end.", nameA, callerid);
	SendClientMessage(targetid, VOX_MSG_OK, msg);
	return 1;
}

public OnVoxCallEnd(playerid, partnerid)
{
	SendClientMessage(playerid, VOX_MSG_WARN, "[Phone] Call ended.");
	if (IsPlayerConnected(partnerid))
	{
		SendClientMessage(partnerid, VOX_MSG_WARN, "[Phone] Call ended.");
	}
	return 1;
}

public OnVoxAdmin(playerid, bool:talking)
{
	if (talking)
	{
		new name[MAX_PLAYER_NAME], msg[96];
		GetPlayerName(playerid, name, sizeof(name));
		format(msg, sizeof(msg), "[Admin Voice] %s is speaking globally.", name);
		SendClientMessageToAll(VOX_MSG_ADMIN, msg);
	}
	return 1;
}

// ----------------------------------------------------------------------------
// Remote Bridges (CallRemoteFunction)
// ----------------------------------------------------------------------------

public VoxFS_SetLocal(playerid, bool:enable)               { return _:Vox_SetLocal(playerid, enable); }
public VoxFS_SetMode(playerid, mode)                       { return _:Vox_SetMode(playerid, VOX_MODE:mode); }
public VoxFS_SetRadio(playerid, bool:enable)               { return _:Vox_SetRadio(playerid, enable); }
public VoxFS_SetFreq(playerid, Float:freq)                 { return _:Vox_SetFreq(playerid, freq); }
public VoxFS_Call(callerid, targetid, bool:keepLocal)      { return _:Vox_Call(callerid, targetid, keepLocal); }
public VoxFS_Hangup(playerid)                              { return _:Vox_Hangup(playerid); }
public VoxFS_Mute(playerid, bool:mute)                     { return _:Vox_Mute(playerid, mute); }
public VoxFS_SetAdmin(playerid, bool:enable)               { return _:Vox_SetAdmin(playerid, enable); }

// ----------------------------------------------------------------------------
// Built-In Commands
// ----------------------------------------------------------------------------

public OnPlayerCommandText(playerid, cmdtext[])
{
	if (strcmp(cmdtext, "/vox", true) == 0)
	{
		new modeName[16], msg[128];
		Vox_GetModeName(Vox_GetMode(playerid), modeName, sizeof(modeName));
		format(msg, sizeof(msg), "[Vox v%s] Mode: %s (%.1fm) | Radio: %s (%.1f MHz) | Call: %s",
			VOX_VERSION,
			modeName,
			Vox_GetRange(playerid),
			Vox_HasRadio(playerid) ? "ON" : "OFF",
			Vox_GetFreq(playerid),
			Vox_InCall(playerid) ? "ACTIVE" : "NONE"
		);
		SendClientMessage(playerid, VOX_MSG_INFO, msg);
		SendClientMessage(playerid, -1, "Commands: /vmode, /radio, /freq <mhz>, /call <id>, /hangup, /mutecall");
		return 1;
	}

	if (strcmp(cmdtext, "/vmode", true) == 0)
	{
		Vox_CycleMode(playerid, IsPlayerAdmin(playerid));
		return 1;
	}

	if (strcmp(cmdtext, "/radio", true) == 0)
	{
		new bool:next = !Vox_HasRadio(playerid);
		Vox_SetRadio(playerid, next);
		SendClientMessage(playerid, VOX_MSG_RADIO, next ? "[Radio] Power ON. Tune with /freq <mhz> and hold [Z]." : "[Radio] Power OFF.");
		return 1;
	}

	if (strcmp(cmdtext, "/freq ", true, 6) == 0)
	{
		new Float:freq = floatstr(cmdtext[6]);
		if (freq < 0.0 || freq > 999.9)
		{
			SendClientMessage(playerid, VOX_MSG_WARN, "[Radio] Usage: /freq <0.0 - 999.9>");
			return 1;
		}
		if (!Vox_HasRadio(playerid) && freq > 0.0)
		{
			Vox_SetRadio(playerid, true);
		}
		Vox_SetFreq(playerid, freq);
		return 1;
	}

	if (strcmp(cmdtext, "/call ", true, 6) == 0)
	{
		new target = strval(cmdtext[6]);
		if (!IsPlayerConnected(target) || target == playerid)
		{
			SendClientMessage(playerid, VOX_MSG_WARN, "[Phone] Invalid player ID.");
			return 1;
		}
		Vox_Call(playerid, target);
		return 1;
	}

	if (strcmp(cmdtext, "/hangup", true) == 0)
	{
		if (!Vox_Hangup(playerid))
		{
			SendClientMessage(playerid, VOX_MSG_WARN, "[Phone] You are not in a call.");
		}
		return 1;
	}

	if (strcmp(cmdtext, "/mutecall", true) == 0)
	{
		if (!Vox_InCall(playerid))
		{
			SendClientMessage(playerid, VOX_MSG_WARN, "[Phone] You are not in a call.");
			return 1;
		}
		new bool:mute = !Vox_IsCallMuted(playerid);
		Vox_MuteCall(playerid, mute);
		SendClientMessage(playerid, VOX_MSG_INFO, mute ? "[Phone] Microphone muted." : "[Phone] Microphone unmuted.");
		return 1;
	}

	// RCON Admin Commands
	if (IsPlayerAdmin(playerid))
	{
		if (strcmp(cmdtext, "/avoice", true) == 0)
		{
			new bool:next = !Vox_IsAdmin(playerid);
			Vox_SetAdmin(playerid, next);
			SendClientMessage(playerid, VOX_MSG_ADMIN, next ? "[Admin Voice] Enabled. Hold [N] to broadcast globally." : "[Admin Voice] Disabled.");
			return 1;
		}

		if (strcmp(cmdtext, "/vmute ", true, 7) == 0)
		{
			new target = strval(cmdtext[7]);
			if (!IsPlayerConnected(target))
			{
				SendClientMessage(playerid, VOX_MSG_WARN, "[Vox] Invalid player ID.");
				return 1;
			}
			new bool:mute = !Vox_IsMuted(target);
			Vox_Mute(target, mute);

			new msg[80];
			format(msg, sizeof(msg), "[Vox] Player %d is now %s.", target, mute ? "MUTED" : "UNMUTED");
			SendClientMessage(playerid, VOX_MSG_OK, msg);
			SendClientMessage(target, VOX_MSG_WARN, mute ? "[Vox] You have been voice-muted by an admin." : "[Vox] Your voice mute has been lifted.");
			return 1;
		}

		if (strcmp(cmdtext, "/veffect", true) == 0)
		{
			new bool:next = !Vox_HasRadioEffect();
			Vox_SetRadioEffect(next);
			SendClientMessage(playerid, VOX_MSG_INFO, next ? "[Radio] Walkie-talkie EQ effect ENABLED." : "[Radio] Walkie-talkie EQ effect DISABLED.");
			return 1;
		}
	}

	return 0;
}
