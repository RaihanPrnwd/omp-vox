/**
 * ============================================================================
 * vox_example.pwn - Complete Server-Side Gamemode Example for omp-vox v2.0.0
 *
 * Maintainer: RaihanPrnwd
 * Repository: https://github.com/RaihanPrnwd/omp-vox
 * License: MIT
 *
 * Demonstrates:
 *   1. Clean v2.0.0 short API (Vox_SetLocal, Vox_CycleMode, Vox_SetRadio,
 *      Vox_SetFreq, Vox_Call, Vox_Hangup, Vox_SetAdmin, Vox_Mute)
 *   2. Simplified callbacks (OnVoxTalk, OnVoxRange, OnVoxFreq, OnVoxRadio,
 *      OnVoxCallStart, OnVoxCallEnd, OnVoxAdmin)
 *   3. Persistent locked faction radio frequency (e.g. Police 911.0 MHz)
 *   4. Walkie-talkie radio EQ audio filter + voice mode cycling
 * ============================================================================
 */

#include <open.mp>
#include <sampvoice>

// Optional compile-time configuration before #include <omp_vox>
#define VOX_RANGE_WHISPER                   (4.0)
#define VOX_RANGE_NORMAL                    (15.0)
#define VOX_RANGE_SHOUT                     (35.0)
#define VOX_RANGE_MEGAPHONE                 (65.0)
#define VOX_DEFAULT_LOCAL_KEY               (0x42) // 'B'
#define VOX_DEFAULT_RADIO_KEY               (0x5A) // 'Z'
#define VOX_DEFAULT_ADMIN_KEY               (0x4E) // 'N'

#include <omp_vox>

#define COLOR_INFO                          (0x33CCFFFF)
#define COLOR_OK                            (0x44DD66FF)
#define COLOR_RADIO                         (0xFF9900FF)
#define COLOR_WARN                          (0xFFAA33FF)
#define COLOR_ADMIN                         (0xFF4444FF)

main()
{
	print("------------------------------------------------------------");
	print("  omp-vox v2.0.0 - Server-Side Gamemode Example");
	print("  https://github.com/RaihanPrnwd/omp-vox");
	print("------------------------------------------------------------");
}

public OnGameModeInit()
{
	SetGameModeText("omp-vox v2.0.0 Demo");
	AddPlayerClass(0, 1958.3783, 1343.1572, 15.3746, 269.1425, WEAPON_FIST, 0, WEAPON_FIST, 0, WEAPON_FIST, 0);

	// Lock persistent Police & Medic channels so they stay allocated even when empty
	Vox_LockFreq(911.0, true);
	Vox_LockFreq(112.0, true);

	// Enable walkie-talkie EQ audio effect on all radio channels
	Vox_SetRadioEffect(true);

	printf("[Example] omp-vox v%s initialized.", VOX_VERSION);
	return 1;
}

public OnPlayerConnect(playerid)
{
	// Enable proximity voice immediately on connect
	Vox_SetLocal(playerid, true);
	Vox_SetMode(playerid, VOX_MODE_NORMAL);

	SendClientMessage(playerid, COLOR_INFO, "Voice ready! Hold [B] to speak. Type /help for voice demo commands.");
	return 1;
}

public OnPlayerSpawn(playerid)
{
	SetPlayerPos(playerid, 1958.3783, 1343.1572, 15.3746);
	return 1;
}

// ----------------------------------------------------------------------------
// Clean v2.0.0 Voice Callbacks
// ----------------------------------------------------------------------------

public OnVoxTalk(playerid, bool:talking)
{
	// Hook your talking icon / 3D label / chat bubble here
	if (talking)
	{
		SetPlayerChatBubble(playerid, "[Speaking...]", COLOR_OK, Vox_GetRange(playerid), 3000);
	}
	return 1;
}

public OnVoxRange(playerid, Float:range, VOX_MODE:mode)
{
	new modeName[16], msg[72];
	Vox_GetModeName(mode, modeName, sizeof(modeName));
	format(msg, sizeof(msg), "[Voice] Switched to %s (%.1fm).", modeName, range);
	SendClientMessage(playerid, COLOR_INFO, msg);
	return 1;
}

public OnVoxFreq(playerid, Float:oldFreq, Float:newFreq)
{
	#pragma unused oldFreq
	new msg[80];
	if (newFreq > 0.0)
	{
		format(msg, sizeof(msg), "[Radio] Frequency set to %.1f MHz (%d online). Hold [Z] to transmit.", newFreq, Vox_CountFreq(newFreq));
	}
	else
	{
		format(msg, sizeof(msg), "[Radio] Left radio frequency.");
	}
	SendClientMessage(playerid, COLOR_RADIO, msg);
	return 1;
}

public OnVoxRadio(playerid, Float:freq, bool:talking)
{
	if (talking)
	{
		new msg[48];
		format(msg, sizeof(msg), "[Radio %.1f MHz...]", freq);
		SetPlayerChatBubble(playerid, msg, COLOR_RADIO, 15.0, 2000);
	}
	return 1;
}

public OnVoxCallStart(callerid, targetid)
{
	SendClientMessage(callerid, COLOR_OK, "[Phone] Call connected. Type /hangup to end.");
	SendClientMessage(targetid, COLOR_OK, "[Phone] Incoming call connected. Type /hangup to end.");
	return 1;
}

public OnVoxCallEnd(playerid, partnerid)
{
	SendClientMessage(playerid, COLOR_WARN, "[Phone] Call ended.");
	if (IsPlayerConnected(partnerid))
	{
		SendClientMessage(partnerid, COLOR_WARN, "[Phone] Call ended.");
	}
	return 1;
}

public OnVoxAdmin(playerid, bool:talking)
{
	if (talking)
	{
		new name[MAX_PLAYER_NAME], msg[96];
		GetPlayerName(playerid, name, sizeof(name));
		format(msg, sizeof(msg), "[Admin Broadcast] %s is speaking to all players.", name);
		SendClientMessageToAll(COLOR_ADMIN, msg);
	}
	return 1;
}

// ----------------------------------------------------------------------------
// Demo Commands
// ----------------------------------------------------------------------------

public OnPlayerCommandText(playerid, cmdtext[])
{
	if (strcmp(cmdtext, "/help", true) == 0)
	{
		SendClientMessage(playerid, COLOR_INFO, "Commands: /vmode, /megaphone, /radio, /freq <mhz>, /call <id>, /hangup, /avoice");
		return 1;
	}

	// Cycle Whisper -> Normal -> Shout
	if (strcmp(cmdtext, "/vmode", true) == 0)
	{
		Vox_CycleMode(playerid);
		return 1;
	}

	// Toggle megaphone range (65m)
	if (strcmp(cmdtext, "/megaphone", true) == 0)
	{
		if (Vox_GetMode(playerid) == VOX_MODE_MEGAPHONE)
		{
			Vox_SetMode(playerid, VOX_MODE_NORMAL);
		}
		else
		{
			Vox_SetMode(playerid, VOX_MODE_MEGAPHONE);
		}
		return 1;
	}

	// Toggle radio power
	if (strcmp(cmdtext, "/radio", true) == 0)
	{
		new bool:next = !Vox_HasRadio(playerid);
		Vox_SetRadio(playerid, next);
		SendClientMessage(playerid, COLOR_RADIO, next ? "[Radio] Turned ON. Use /freq 911.0 and hold [Z]." : "[Radio] Turned OFF.");
		return 1;
	}

	// Tune radio frequency
	if (strcmp(cmdtext, "/freq ", true, 6) == 0)
	{
		new Float:freq = floatstr(cmdtext[6]);
		if (freq < 0.0 || freq > 999.9)
		{
			SendClientMessage(playerid, COLOR_WARN, "Usage: /freq <0.0 - 999.9>");
			return 1;
		}
		if (!Vox_HasRadio(playerid) && freq > 0.0) Vox_SetRadio(playerid, true);
		Vox_SetFreq(playerid, freq);
		return 1;
	}

	// Start 1-on-1 phone call
	if (strcmp(cmdtext, "/call ", true, 6) == 0)
	{
		new target = strval(cmdtext[6]);
		if (!Vox_Call(playerid, target))
		{
			SendClientMessage(playerid, COLOR_WARN, "Usage: /call <online playerid>");
		}
		return 1;
	}

	// End phone call
	if (strcmp(cmdtext, "/hangup", true) == 0)
	{
		if (!Vox_Hangup(playerid))
		{
			SendClientMessage(playerid, COLOR_WARN, "You are not in a call.");
		}
		return 1;
	}

	// Admin global voice toggle (RCON)
	if (strcmp(cmdtext, "/avoice", true) == 0)
	{
		if (!IsPlayerAdmin(playerid)) return 0;
		new bool:next = !Vox_IsAdmin(playerid);
		Vox_SetAdmin(playerid, next);
		SendClientMessage(playerid, COLOR_ADMIN, next ? "[Admin] Global voice enabled. Hold [N] to broadcast." : "[Admin] Global voice disabled.");
		return 1;
	}

	return 0;
}
