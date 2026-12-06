#if defined _omp_vox_included
	#endinput
#endif
#define _omp_vox_included

/**
 * ============================================================================
 * omp_vox v2.0.0 - Clean, Optimized Roleplay Voice Wrapper for open.mp & SA:MP
 * Built on SampVoice (Sv* natives)
 *
 * Maintainer: RaihanPrnwd
 * Repository: https://github.com/RaihanPrnwd/omp-vox
 * License: MIT
 *
 * Highlights (v2.0.0):
 *   - Short, intuitive function & callback names (Vox_* & OnVox*)
 *   - Zero O(MAX_PLAYERS) loops: native C++ SLStream proximity + GStream calls
 *   - Built-in voice modes (Whisper / Normal / Shout / Megaphone) + CycleMode
 *   - Radio (HT) channels with optional walkie-talkie EQ audio filter
 *   - Admin push-to-talk key, global server mute, mic/version helpers
 *   - Leak-free stream & effect cleanup on exit + optional v1.0 compat aliases
 * ============================================================================
 */

#tryinclude <sampvoice>
#if !defined _sampvoice_included
	#error "[omp_vox] Please include <sampvoice> before <omp_vox>."
#endif

// ----------------------------------------------------------------------------
// Configuration Defaults (override before #include <omp_vox>)
// ----------------------------------------------------------------------------

#if !defined VOX_VERSION
	#define VOX_VERSION                         "2.0.0"
#endif

#if !defined VOX_RANGE_WHISPER
	#define VOX_RANGE_WHISPER                   (4.0)
#endif

#if !defined VOX_RANGE_NORMAL
	#define VOX_RANGE_NORMAL                    (15.0)
#endif

#if !defined VOX_RANGE_SHOUT
	#define VOX_RANGE_SHOUT                     (35.0)
#endif

#if !defined VOX_RANGE_MEGAPHONE
	#define VOX_RANGE_MEGAPHONE                 (65.0)
#endif

#if !defined VOX_DEFAULT_LOCAL_DISTANCE
	#define VOX_DEFAULT_LOCAL_DISTANCE          VOX_RANGE_NORMAL
#endif

#if !defined VOX_DEFAULT_LOCAL_KEY
	#define VOX_DEFAULT_LOCAL_KEY               (0x42) // 'B'
#endif

#if !defined VOX_DEFAULT_RADIO_KEY
	#define VOX_DEFAULT_RADIO_KEY               (0x5A) // 'Z'
#endif

#if !defined VOX_DEFAULT_ADMIN_KEY
	#define VOX_DEFAULT_ADMIN_KEY               (0x4E) // 'N'
#endif

#if !defined VOX_MAX_CHANNELS
	#define VOX_MAX_CHANNELS                    (128)
#endif

#if !defined VOX_FREQ_MULTIPLIER
	#define VOX_FREQ_MULTIPLIER                 (10)
#endif

#if !defined VOX_COLOR_LOCAL
	#define VOX_COLOR_LOCAL                     (0x00FF00AA)
#endif

#if !defined VOX_COLOR_RADIO
	#define VOX_COLOR_RADIO                     (0xFF9900AA)
#endif

#if !defined VOX_COLOR_PHONE
	#define VOX_COLOR_PHONE                     (0x0099FFAA)
#endif

#if !defined VOX_COLOR_ADMIN
	#define VOX_COLOR_ADMIN                     (0xFF0000AA)
#endif

// ----------------------------------------------------------------------------
// Enumerations
// ----------------------------------------------------------------------------

enum VOX_MODE
{
	VOX_MODE_WHISPER = 0,
	VOX_MODE_NORMAL,
	VOX_MODE_SHOUT,
	VOX_MODE_MEGAPHONE,
	VOX_MODE_CUSTOM
};

enum VOX_KEY
{
	VOX_KEY_LOCAL = 0,
	VOX_KEY_RADIO,
	VOX_KEY_ADMIN
};

// ----------------------------------------------------------------------------
// Simplified Callbacks (define any of these in your gamemode/filterscript)
// ----------------------------------------------------------------------------

#if !defined VOX_DISABLE_CALLBACKS
	forward OnVoxTalk(playerid, bool:talking);
	forward OnVoxRange(playerid, Float:range, VOX_MODE:mode);
	forward OnVoxFreq(playerid, Float:oldFreq, Float:newFreq);
	forward OnVoxRadio(playerid, Float:freq, bool:talking);
	forward OnVoxCallStart(callerid, targetid);
	forward OnVoxCallEnd(playerid, partnerid);
	forward OnVoxAdmin(playerid, bool:talking);
#endif

// Forward declarations for internal cross-calls
forward bool:Vox_RadioTalk(playerid, bool:talking);
forward bool:Vox_Hangup(playerid);
forward bool:Vox_AdminTalk(playerid, bool:talking);

// ----------------------------------------------------------------------------
// Packed Internal State (cache-friendly single struct per player)
// ----------------------------------------------------------------------------

enum E_VOX_PLAYER
{
	SV_SLSTREAM:eVoxLocalStream,
	Float:eVoxRange,
	VOX_MODE:eVoxMode,
	bool:eVoxLocal,
	bool:eVoxLocalMuted,
	bool:eVoxTalking,
	bool:eVoxMuted,

	bool:eVoxRadio,
	eVoxFreqKey,
	bool:eVoxRadioTalking,

	eVoxPartner,
	SV_GSTREAM:eVoxCallStream,
	bool:eVoxCallKeepLocal,
	bool:eVoxCallMuted,

	bool:eVoxAdmin,
	bool:eVoxAdminTalking,
	bool:eVoxAdminDeafened
};

enum E_VOX_CHANNEL
{
	bool:eChanUsed,
	eChanFreqKey,
	SV_GSTREAM:eChanStream,
	bool:eChanLocked,
	eChanListeners
};

static stock s_Vox[MAX_PLAYERS][E_VOX_PLAYER];
static stock s_VoxChan[VOX_MAX_CHANNELS][E_VOX_CHANNEL];

static stock Float:s_VoxDefaultRange = VOX_DEFAULT_LOCAL_DISTANCE;
static stock s_VoxKeys[3] = { VOX_DEFAULT_LOCAL_KEY, VOX_DEFAULT_RADIO_KEY, VOX_DEFAULT_ADMIN_KEY };
static stock SV_GSTREAM:s_VoxAdminStream = SV_NULL;
static stock SV_EFFECT:s_VoxRadioEffect = SV_NULL;
static stock bool:s_VoxRadioEffectOn = false;

static const s_VoxModeName[5][12] =
{
	"Whisper",
	"Normal",
	"Shout",
	"Megaphone",
	"Custom"
};

// ----------------------------------------------------------------------------
// Internal Helpers
// ----------------------------------------------------------------------------

static stock bool:Vox_IsValidPlayer(playerid)
{
	return (playerid >= 0 && playerid < MAX_PLAYERS && IsPlayerConnected(playerid));
}

static stock bool:Vox_NeedsRecord(playerid)
{
	return (s_Vox[playerid][eVoxTalking] ||
	        s_Vox[playerid][eVoxRadioTalking] ||
	        s_Vox[playerid][eVoxAdminTalking] ||
	        s_Vox[playerid][eVoxPartner] != INVALID_PLAYER_ID);
}

static stock Vox_SyncRecord(playerid)
{
	if (!Vox_NeedsRecord(playerid))
	{
		SvStopRecord(playerid);
	}
}

static stock Vox_EncodeFreq(Float:freq)
{
	if (freq <= 0.0) return 0;
	return floatround(freq * float(VOX_FREQ_MULTIPLIER), floatround_round);
}

static stock Float:Vox_DecodeFreq(freqKey)
{
	if (freqKey <= 0) return 0.0;
	return float(freqKey) / float(VOX_FREQ_MULTIPLIER);
}

static stock Float:Vox_ModeToRange(VOX_MODE:mode)
{
	switch (mode)
	{
		case VOX_MODE_WHISPER:   return VOX_RANGE_WHISPER;
		case VOX_MODE_NORMAL:    return s_VoxDefaultRange;
		case VOX_MODE_SHOUT:     return VOX_RANGE_SHOUT;
		case VOX_MODE_MEGAPHONE: return VOX_RANGE_MEGAPHONE;
		default:                 return s_VoxDefaultRange;
	}
}

static stock Vox_FindChan(freqKey)
{
	if (freqKey <= 0) return -1;
	for (new i = 0; i < VOX_MAX_CHANNELS; i++)
	{
		if (s_VoxChan[i][eChanUsed] && s_VoxChan[i][eChanFreqKey] == freqKey)
		{
			return i;
		}
	}
	return -1;
}

static stock Vox_EnsureRadioEffect()
{
	if (s_VoxRadioEffectOn && s_VoxRadioEffect == SV_NULL)
	{
		// Classic walkie-talkie bandpass EQ boost around 1.8 kHz
		s_VoxRadioEffect = SvEffectCreateParameq(1, 1800.0, 12.0, 6.0);
	}
}

static stock Vox_GetOrCreateChan(freqKey)
{
	if (freqKey <= 0) return -1;
	new slot = Vox_FindChan(freqKey);
	if (slot != -1) return slot;

	for (new i = 0; i < VOX_MAX_CHANNELS; i++)
	{
		if (!s_VoxChan[i][eChanUsed])
		{
			new label[16];
			format(label, sizeof(label), "Radio_%d", freqKey);

			s_VoxChan[i][eChanUsed] = true;
			s_VoxChan[i][eChanFreqKey] = freqKey;
			s_VoxChan[i][eChanLocked] = false;
			s_VoxChan[i][eChanListeners] = 0;
			s_VoxChan[i][eChanStream] = SvCreateGStream(VOX_COLOR_RADIO, label);

			if (s_VoxRadioEffectOn && s_VoxChan[i][eChanStream] != SV_NULL)
			{
				Vox_EnsureRadioEffect();
				if (s_VoxRadioEffect != SV_NULL)
				{
					SvEffectAttachStream(s_VoxRadioEffect, s_VoxChan[i][eChanStream]);
				}
			}
			return i;
		}
	}
	return -1;
}

static stock Vox_PruneChan(slot)
{
	if (slot < 0 || slot >= VOX_MAX_CHANNELS || !s_VoxChan[slot][eChanUsed])
	{
		return;
	}
	if (s_VoxChan[slot][eChanListeners] <= 0 && !s_VoxChan[slot][eChanLocked])
	{
		if (s_VoxChan[slot][eChanStream] != SV_NULL)
		{
			if (s_VoxRadioEffect != SV_NULL)
			{
				SvEffectDetachStream(s_VoxRadioEffect, s_VoxChan[slot][eChanStream]);
			}
			SvDeleteStream(s_VoxChan[slot][eChanStream]);
			s_VoxChan[slot][eChanStream] = SV_NULL;
		}
		s_VoxChan[slot][eChanUsed] = false;
		s_VoxChan[slot][eChanFreqKey] = 0;
		s_VoxChan[slot][eChanLocked] = false;
		s_VoxChan[slot][eChanListeners] = 0;
	}
}

static stock Vox_EnsureAdminStream()
{
	if (s_VoxAdminStream == SV_NULL)
	{
		new label[8] = "Admin";
		s_VoxAdminStream = SvCreateGStream(VOX_COLOR_ADMIN, label);
	}
}

static stock Vox_StopLocalTalk(playerid)
{
	if (!s_Vox[playerid][eVoxTalking]) return;

	if (s_Vox[playerid][eVoxLocalStream] != SV_NULL)
	{
		SvDetachSpeakerFromStream(s_Vox[playerid][eVoxLocalStream], playerid);
	}
	s_Vox[playerid][eVoxTalking] = false;
	Vox_SyncRecord(playerid);

	#if !defined VOX_DISABLE_CALLBACKS
		if (funcidx("OnVoxTalk") != -1)
		{
			CallLocalFunction("OnVoxTalk", "ii", playerid, 0);
		}
	#endif
}

// ----------------------------------------------------------------------------
// 1. Client Info, Global Mute & Key Configuration
// ----------------------------------------------------------------------------

stock bool:Vox_HasMic(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return bool:SvHasMicro(playerid);
}

stock Vox_GetVersion(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return 0;
	return _:SvGetVersion(playerid);
}

stock bool:Vox_Mute(playerid, bool:mute)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	s_Vox[playerid][eVoxMuted] = mute;
	if (mute)
	{
		SvMutePlayerEnable(playerid);
		Vox_StopLocalTalk(playerid);
		if (s_Vox[playerid][eVoxRadioTalking]) Vox_RadioTalk(playerid, false);
		if (s_Vox[playerid][eVoxAdminTalking]) Vox_AdminTalk(playerid, false);
	}
	else
	{
		SvMutePlayerDisable(playerid);
	}
	return true;
}

stock bool:Vox_IsMuted(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxMuted] || bool:SvMutePlayerStatus(playerid);
}

stock bool:Vox_SetKey(VOX_KEY:type, key)
{
	new idx = _:type;
	if (idx < 0 || idx >= 3 || key <= 0) return false;

	new oldKey = s_VoxKeys[idx];
	if (oldKey == key) return true;
	s_VoxKeys[idx] = key;

	// Re-bind active connected players immediately
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (!IsPlayerConnected(i)) continue;

		if (type == VOX_KEY_LOCAL && s_Vox[i][eVoxLocal] && !s_Vox[i][eVoxLocalMuted])
		{
			SvRemoveKey(i, oldKey);
			SvAddKey(i, key);
		}
		else if (type == VOX_KEY_RADIO && s_Vox[i][eVoxRadio])
		{
			SvRemoveKey(i, oldKey);
			SvAddKey(i, key);
		}
		else if (type == VOX_KEY_ADMIN && s_Vox[i][eVoxAdmin])
		{
			SvRemoveKey(i, oldKey);
			SvAddKey(i, key);
		}
	}
	return true;
}

stock Vox_GetKey(VOX_KEY:type)
{
	new idx = _:type;
	if (idx < 0 || idx >= 3) return 0;
	return s_VoxKeys[idx];
}

// ----------------------------------------------------------------------------
// 2. Local Proximity Voice API (Native C++ SLStream — Zero Loops!)
// ----------------------------------------------------------------------------

stock bool:Vox_SetLocal(playerid, bool:enable)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	if (enable)
	{
		if (s_Vox[playerid][eVoxLocalStream] == SV_NULL)
		{
			new Float:dist = (s_Vox[playerid][eVoxRange] > 0.0) ? s_Vox[playerid][eVoxRange] : s_VoxDefaultRange;
			new label[16];
			format(label, sizeof(label), "Local_%d", playerid);
			// Static Local Stream streams automatically to all nearby players in C++
			s_Vox[playerid][eVoxLocalStream] = SvCreateSLStreamAtPlayer(dist, playerid, VOX_COLOR_LOCAL, label);
		}

		s_Vox[playerid][eVoxLocal] = true;
		if (!s_Vox[playerid][eVoxLocalMuted] &&
		    (s_Vox[playerid][eVoxPartner] == INVALID_PLAYER_ID || s_Vox[playerid][eVoxCallKeepLocal]))
		{
			SvAddKey(playerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
		}
	}
	else
	{
		s_Vox[playerid][eVoxLocal] = false;
		SvRemoveKey(playerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
		Vox_StopLocalTalk(playerid);
	}
	return true;
}

stock bool:Vox_HasLocal(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxLocal];
}

stock bool:Vox_SetRange(playerid, Float:range, VOX_MODE:mode = VOX_MODE_CUSTOM)
{
	if (!Vox_IsValidPlayer(playerid) || range <= 0.0) return false;

	s_Vox[playerid][eVoxRange] = range;
	s_Vox[playerid][eVoxMode] = mode;

	if (s_Vox[playerid][eVoxLocalStream] != SV_NULL)
	{
		SvUpdateDistanceForLStream(s_Vox[playerid][eVoxLocalStream], range);
	}

	#if !defined VOX_DISABLE_CALLBACKS
		if (funcidx("OnVoxRange") != -1)
		{
			CallLocalFunction("OnVoxRange", "ifi", playerid, range, _:mode);
		}
	#endif
	return true;
}

stock Float:Vox_GetRange(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return 0.0;
	return s_Vox[playerid][eVoxRange];
}

stock bool:Vox_SetMode(playerid, VOX_MODE:mode)
{
	if (mode < VOX_MODE_WHISPER || mode > VOX_MODE_MEGAPHONE) return false;
	return Vox_SetRange(playerid, Vox_ModeToRange(mode), mode);
}

stock VOX_MODE:Vox_GetMode(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return VOX_MODE_NORMAL;
	return s_Vox[playerid][eVoxMode];
}

stock VOX_MODE:Vox_CycleMode(playerid, bool:includeMegaphone = false)
{
	if (!Vox_IsValidPlayer(playerid)) return VOX_MODE_NORMAL;

	new maxMode = includeMegaphone ? (_:VOX_MODE_MEGAPHONE) : (_:VOX_MODE_SHOUT);
	new next = (_:s_Vox[playerid][eVoxMode] + 1);
	if (next > maxMode)
	{
		next = _:VOX_MODE_WHISPER;
	}
	Vox_SetMode(playerid, VOX_MODE:next);
	return VOX_MODE:next;
}

stock Vox_GetModeName(VOX_MODE:mode, output[], size = sizeof(output))
{
	new idx = _:mode;
	if (idx < 0 || idx >= sizeof(s_VoxModeName))
	{
		output[0] = EOS;
		return 0;
	}
	format(output, size, "%s", s_VoxModeName[idx]);
	return 1;
}

stock bool:Vox_SetDefaultRange(Float:range)
{
	if (range <= 0.0) return false;
	s_VoxDefaultRange = range;
	return true;
}

stock Float:Vox_GetDefaultRange()
{
	return s_VoxDefaultRange;
}

stock bool:Vox_MuteLocal(playerid, bool:mute)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	s_Vox[playerid][eVoxLocalMuted] = mute;
	if (mute)
	{
		SvRemoveKey(playerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
		Vox_StopLocalTalk(playerid);
	}
	else if (s_Vox[playerid][eVoxLocal] &&
	         (s_Vox[playerid][eVoxPartner] == INVALID_PLAYER_ID || s_Vox[playerid][eVoxCallKeepLocal]))
	{
		SvAddKey(playerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
	}
	return true;
}

stock bool:Vox_IsLocalMuted(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxLocalMuted];
}

stock bool:Vox_IsTalking(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxTalking];
}

// ----------------------------------------------------------------------------
// 3. Radio / Handy Talky (HT) API
// ----------------------------------------------------------------------------

stock bool:Vox_SetRadio(playerid, bool:enable)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	if (enable)
	{
		s_Vox[playerid][eVoxRadio] = true;
		SvAddKey(playerid, s_VoxKeys[_:VOX_KEY_RADIO]);

		new freqKey = s_Vox[playerid][eVoxFreqKey];
		if (freqKey > 0)
		{
			new slot = Vox_GetOrCreateChan(freqKey);
			if (slot != -1 && s_VoxChan[slot][eChanStream] != SV_NULL)
			{
				if (!SvHasListenerInStream(s_VoxChan[slot][eChanStream], playerid))
				{
					SvAttachListenerToStream(s_VoxChan[slot][eChanStream], playerid);
					s_VoxChan[slot][eChanListeners]++;
				}
			}
		}
	}
	else
	{
		s_Vox[playerid][eVoxRadio] = false;
		SvRemoveKey(playerid, s_VoxKeys[_:VOX_KEY_RADIO]);

		if (s_Vox[playerid][eVoxRadioTalking])
		{
			Vox_RadioTalk(playerid, false);
		}

		new freqKey = s_Vox[playerid][eVoxFreqKey];
		if (freqKey > 0)
		{
			new slot = Vox_FindChan(freqKey);
			if (slot != -1 && s_VoxChan[slot][eChanStream] != SV_NULL)
			{
				if (SvHasListenerInStream(s_VoxChan[slot][eChanStream], playerid))
				{
					SvDetachListenerFromStream(s_VoxChan[slot][eChanStream], playerid);
					s_VoxChan[slot][eChanListeners]--;
					Vox_PruneChan(slot);
				}
			}
		}
	}
	return true;
}

stock bool:Vox_HasRadio(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxRadio];
}

stock bool:Vox_SetFreq(playerid, Float:freq)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	new oldKey = s_Vox[playerid][eVoxFreqKey];
	new Float:oldFreq = Vox_DecodeFreq(oldKey);
	new newKey = Vox_EncodeFreq(freq);

	if (oldKey == newKey) return true;

	if (s_Vox[playerid][eVoxRadioTalking])
	{
		Vox_RadioTalk(playerid, false);
	}

	if (oldKey > 0)
	{
		new oldSlot = Vox_FindChan(oldKey);
		if (oldSlot != -1 && s_VoxChan[oldSlot][eChanStream] != SV_NULL)
		{
			if (SvHasListenerInStream(s_VoxChan[oldSlot][eChanStream], playerid))
			{
				SvDetachListenerFromStream(s_VoxChan[oldSlot][eChanStream], playerid);
				s_VoxChan[oldSlot][eChanListeners]--;
				Vox_PruneChan(oldSlot);
			}
		}
	}

	s_Vox[playerid][eVoxFreqKey] = newKey;

	if (s_Vox[playerid][eVoxRadio] && newKey > 0)
	{
		new newSlot = Vox_GetOrCreateChan(newKey);
		if (newSlot != -1 && s_VoxChan[newSlot][eChanStream] != SV_NULL)
		{
			if (!SvHasListenerInStream(s_VoxChan[newSlot][eChanStream], playerid))
			{
				SvAttachListenerToStream(s_VoxChan[newSlot][eChanStream], playerid);
				s_VoxChan[newSlot][eChanListeners]++;
			}
		}
	}

	#if !defined VOX_DISABLE_CALLBACKS
		if (funcidx("OnVoxFreq") != -1)
		{
			CallLocalFunction("OnVoxFreq", "iff", playerid, oldFreq, Vox_DecodeFreq(newKey));
		}
	#endif
	return true;
}

stock Float:Vox_GetFreq(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return 0.0;
	return Vox_DecodeFreq(s_Vox[playerid][eVoxFreqKey]);
}

stock bool:Vox_RadioTalk(playerid, bool:talking)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	if (talking && (!s_Vox[playerid][eVoxRadio] || s_Vox[playerid][eVoxMuted])) return false;

	new freqKey = s_Vox[playerid][eVoxFreqKey];
	if (talking && freqKey <= 0) return false;

	new slot = Vox_FindChan(freqKey);
	if (talking)
	{
		if (slot == -1) slot = Vox_GetOrCreateChan(freqKey);
		if (slot == -1 || s_VoxChan[slot][eChanStream] == SV_NULL) return false;

		s_Vox[playerid][eVoxRadioTalking] = true;
		SvAttachSpeakerToStream(s_VoxChan[slot][eChanStream], playerid);
		SvStartRecord(playerid);

		#if !defined VOX_DISABLE_CALLBACKS
			if (funcidx("OnVoxRadio") != -1)
			{
				CallLocalFunction("OnVoxRadio", "ifi", playerid, Vox_DecodeFreq(freqKey), 1);
			}
		#endif
	}
	else if (s_Vox[playerid][eVoxRadioTalking])
	{
		s_Vox[playerid][eVoxRadioTalking] = false;
		if (slot != -1 && s_VoxChan[slot][eChanStream] != SV_NULL)
		{
			SvDetachSpeakerFromStream(s_VoxChan[slot][eChanStream], playerid);
		}
		Vox_SyncRecord(playerid);

		#if !defined VOX_DISABLE_CALLBACKS
			if (funcidx("OnVoxRadio") != -1)
			{
				CallLocalFunction("OnVoxRadio", "ifi", playerid, Vox_DecodeFreq(freqKey), 0);
			}
		#endif
	}
	return true;
}

stock bool:Vox_IsRadioTalking(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxRadioTalking];
}

stock bool:Vox_LockFreq(Float:freq, bool:locked)
{
	new freqKey = Vox_EncodeFreq(freq);
	if (freqKey <= 0) return false;

	new slot = Vox_GetOrCreateChan(freqKey);
	if (slot == -1) return false;

	s_VoxChan[slot][eChanLocked] = locked;
	if (!locked) Vox_PruneChan(slot);
	return true;
}

stock bool:Vox_IsFreqLocked(Float:freq)
{
	new slot = Vox_FindChan(Vox_EncodeFreq(freq));
	return (slot != -1) ? s_VoxChan[slot][eChanLocked] : false;
}

stock Vox_CountFreq(Float:freq)
{
	new slot = Vox_FindChan(Vox_EncodeFreq(freq));
	return (slot != -1) ? s_VoxChan[slot][eChanListeners] : 0;
}

stock bool:Vox_SetRadioEffect(bool:enabled)
{
	s_VoxRadioEffectOn = enabled;
	if (enabled)
	{
		Vox_EnsureRadioEffect();
		if (s_VoxRadioEffect != SV_NULL)
		{
			for (new i = 0; i < VOX_MAX_CHANNELS; i++)
			{
				if (s_VoxChan[i][eChanUsed] && s_VoxChan[i][eChanStream] != SV_NULL)
				{
					SvEffectAttachStream(s_VoxRadioEffect, s_VoxChan[i][eChanStream]);
				}
			}
		}
	}
	else if (s_VoxRadioEffect != SV_NULL)
	{
		for (new i = 0; i < VOX_MAX_CHANNELS; i++)
		{
			if (s_VoxChan[i][eChanUsed] && s_VoxChan[i][eChanStream] != SV_NULL)
			{
				SvEffectDetachStream(s_VoxRadioEffect, s_VoxChan[i][eChanStream]);
			}
		}
		SvEffectDelete(s_VoxRadioEffect);
		s_VoxRadioEffect = SV_NULL;
	}
	return true;
}

stock bool:Vox_HasRadioEffect()
{
	return s_VoxRadioEffectOn;
}

// ----------------------------------------------------------------------------
// 4. Phone Call Voice API (Lightweight GStream — Works Across All Interiors!)
// ----------------------------------------------------------------------------

stock bool:Vox_Call(callerid, targetid, bool:keepLocal = true)
{
	if (!Vox_IsValidPlayer(callerid) || !Vox_IsValidPlayer(targetid) || callerid == targetid)
	{
		return false;
	}

	if (s_Vox[callerid][eVoxPartner] != INVALID_PLAYER_ID) Vox_Hangup(callerid);
	if (s_Vox[targetid][eVoxPartner] != INVALID_PLAYER_ID) Vox_Hangup(targetid);

	new labelA[20], labelB[20];
	format(labelA, sizeof(labelA), "Call_%d", callerid);
	format(labelB, sizeof(labelB), "Call_%d", targetid);

	// Use Global Streams (zero 3D distance overhead, works across any interior/VW)
	s_Vox[callerid][eVoxCallStream] = SvCreateGStream(VOX_COLOR_PHONE, labelA);
	s_Vox[targetid][eVoxCallStream] = SvCreateGStream(VOX_COLOR_PHONE, labelB);

	if (s_Vox[callerid][eVoxCallStream] != SV_NULL)
	{
		SvAttachSpeakerToStream(s_Vox[callerid][eVoxCallStream], callerid);
		SvAttachListenerToStream(s_Vox[callerid][eVoxCallStream], targetid);
	}
	if (s_Vox[targetid][eVoxCallStream] != SV_NULL)
	{
		SvAttachSpeakerToStream(s_Vox[targetid][eVoxCallStream], targetid);
		SvAttachListenerToStream(s_Vox[targetid][eVoxCallStream], callerid);
	}

	s_Vox[callerid][eVoxPartner] = targetid;
	s_Vox[targetid][eVoxPartner] = callerid;
	s_Vox[callerid][eVoxCallKeepLocal] = keepLocal;
	s_Vox[targetid][eVoxCallKeepLocal] = keepLocal;
	s_Vox[callerid][eVoxCallMuted] = false;
	s_Vox[targetid][eVoxCallMuted] = false;

	if (!keepLocal)
	{
		SvRemoveKey(callerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
		SvRemoveKey(targetid, s_VoxKeys[_:VOX_KEY_LOCAL]);
		Vox_StopLocalTalk(callerid);
		Vox_StopLocalTalk(targetid);
	}

	SvStartRecord(callerid);
	SvStartRecord(targetid);

	#if !defined VOX_DISABLE_CALLBACKS
		if (funcidx("OnVoxCallStart") != -1)
		{
			CallLocalFunction("OnVoxCallStart", "ii", callerid, targetid);
		}
	#endif
	return true;
}

stock bool:Vox_Hangup(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	new partnerid = s_Vox[playerid][eVoxPartner];
	if (partnerid == INVALID_PLAYER_ID) return false;

	if (s_Vox[playerid][eVoxCallStream] != SV_NULL)
	{
		SvDeleteStream(s_Vox[playerid][eVoxCallStream]);
		s_Vox[playerid][eVoxCallStream] = SV_NULL;
	}
	if (Vox_IsValidPlayer(partnerid) && s_Vox[partnerid][eVoxCallStream] != SV_NULL)
	{
		SvDeleteStream(s_Vox[partnerid][eVoxCallStream]);
		s_Vox[partnerid][eVoxCallStream] = SV_NULL;
	}

	s_Vox[playerid][eVoxPartner] = INVALID_PLAYER_ID;
	s_Vox[playerid][eVoxCallKeepLocal] = true;
	s_Vox[playerid][eVoxCallMuted] = false;

	if (s_Vox[playerid][eVoxLocal] && !s_Vox[playerid][eVoxLocalMuted])
	{
		SvAddKey(playerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
	}
	Vox_SyncRecord(playerid);

	if (Vox_IsValidPlayer(partnerid))
	{
		s_Vox[partnerid][eVoxPartner] = INVALID_PLAYER_ID;
		s_Vox[partnerid][eVoxCallKeepLocal] = true;
		s_Vox[partnerid][eVoxCallMuted] = false;

		if (s_Vox[partnerid][eVoxLocal] && !s_Vox[partnerid][eVoxLocalMuted])
		{
			SvAddKey(partnerid, s_VoxKeys[_:VOX_KEY_LOCAL]);
		}
		Vox_SyncRecord(partnerid);
	}

	#if !defined VOX_DISABLE_CALLBACKS
		if (funcidx("OnVoxCallEnd") != -1)
		{
			CallLocalFunction("OnVoxCallEnd", "ii", playerid, partnerid);
		}
	#endif
	return true;
}

stock bool:Vox_InCall(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return (s_Vox[playerid][eVoxPartner] != INVALID_PLAYER_ID);
}

stock Vox_GetPartner(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return INVALID_PLAYER_ID;
	return s_Vox[playerid][eVoxPartner];
}

stock bool:Vox_MuteCall(playerid, bool:mute)
{
	if (!Vox_IsValidPlayer(playerid) || s_Vox[playerid][eVoxPartner] == INVALID_PLAYER_ID)
	{
		return false;
	}

	s_Vox[playerid][eVoxCallMuted] = mute;
	if (s_Vox[playerid][eVoxCallStream] != SV_NULL)
	{
		if (mute)
		{
			SvDetachSpeakerFromStream(s_Vox[playerid][eVoxCallStream], playerid);
		}
		else
		{
			SvAttachSpeakerToStream(s_Vox[playerid][eVoxCallStream], playerid);
		}
	}
	return true;
}

stock bool:Vox_IsCallMuted(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxCallMuted];
}

// ----------------------------------------------------------------------------
// 5. Global Admin Broadcast API (with Optional Push-To-Talk Key)
// ----------------------------------------------------------------------------

stock bool:Vox_SetAdmin(playerid, bool:enable)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	Vox_EnsureAdminStream();
	s_Vox[playerid][eVoxAdmin] = enable;

	if (enable)
	{
		SvAddKey(playerid, s_VoxKeys[_:VOX_KEY_ADMIN]);
	}
	else
	{
		SvRemoveKey(playerid, s_VoxKeys[_:VOX_KEY_ADMIN]);
		if (s_Vox[playerid][eVoxAdminTalking])
		{
			Vox_AdminTalk(playerid, false);
		}
	}
	return true;
}

stock bool:Vox_IsAdmin(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxAdmin];
}

stock bool:Vox_AdminTalk(playerid, bool:talking)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	if (talking && (!s_Vox[playerid][eVoxAdmin] || s_Vox[playerid][eVoxMuted])) return false;

	Vox_EnsureAdminStream();

	if (talking)
	{
		s_Vox[playerid][eVoxAdminTalking] = true;
		SvAttachSpeakerToStream(s_VoxAdminStream, playerid);
		SvStartRecord(playerid);

		#if !defined VOX_DISABLE_CALLBACKS
			if (funcidx("OnVoxAdmin") != -1)
			{
				CallLocalFunction("OnVoxAdmin", "ii", playerid, 1);
			}
		#endif
	}
	else if (s_Vox[playerid][eVoxAdminTalking])
	{
		s_Vox[playerid][eVoxAdminTalking] = false;
		SvDetachSpeakerFromStream(s_VoxAdminStream, playerid);
		Vox_SyncRecord(playerid);

		#if !defined VOX_DISABLE_CALLBACKS
			if (funcidx("OnVoxAdmin") != -1)
			{
				CallLocalFunction("OnVoxAdmin", "ii", playerid, 0);
			}
		#endif
	}
	return true;
}

stock bool:Vox_IsAdminTalking(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxAdminTalking];
}

stock bool:Vox_DeafenAdmin(playerid, bool:deafen)
{
	if (!Vox_IsValidPlayer(playerid)) return false;

	Vox_EnsureAdminStream();
	s_Vox[playerid][eVoxAdminDeafened] = deafen;

	if (deafen)
	{
		SvDetachListenerFromStream(s_VoxAdminStream, playerid);
	}
	else if (!SvHasListenerInStream(s_VoxAdminStream, playerid))
	{
		SvAttachListenerToStream(s_VoxAdminStream, playerid);
	}
	return true;
}

stock bool:Vox_IsAdminDeafened(playerid)
{
	if (!Vox_IsValidPlayer(playerid)) return false;
	return s_Vox[playerid][eVoxAdminDeafened];
}

// ----------------------------------------------------------------------------
// 6. Lifecycle & Leak-Free Cleanup
// ----------------------------------------------------------------------------

stock Vox_InitPlayer(playerid)
{
	if (playerid < 0 || playerid >= MAX_PLAYERS) return 0;

	static const empty[E_VOX_PLAYER];
	s_Vox[playerid] = empty;
	s_Vox[playerid][eVoxRange] = s_VoxDefaultRange;
	s_Vox[playerid][eVoxMode] = VOX_MODE_NORMAL;
	s_Vox[playerid][eVoxPartner] = INVALID_PLAYER_ID;
	s_Vox[playerid][eVoxCallKeepLocal] = true;

	Vox_EnsureAdminStream();
	if (s_VoxAdminStream != SV_NULL && !SvHasListenerInStream(s_VoxAdminStream, playerid))
	{
		SvAttachListenerToStream(s_VoxAdminStream, playerid);
	}
	return 1;
}

stock Vox_CleanupPlayer(playerid)
{
	if (playerid < 0 || playerid >= MAX_PLAYERS) return 0;

	// 1. Phone call cleanup
	if (s_Vox[playerid][eVoxPartner] != INVALID_PLAYER_ID)
	{
		Vox_Hangup(playerid);
	}
	if (s_Vox[playerid][eVoxCallStream] != SV_NULL)
	{
		SvDeleteStream(s_Vox[playerid][eVoxCallStream]);
		s_Vox[playerid][eVoxCallStream] = SV_NULL;
	}

	// 2. Radio cleanup
	if (s_Vox[playerid][eVoxRadioTalking])
	{
		Vox_RadioTalk(playerid, false);
	}
	new freqKey = s_Vox[playerid][eVoxFreqKey];
	if (freqKey > 0)
	{
		new slot = Vox_FindChan(freqKey);
		if (slot != -1 && s_VoxChan[slot][eChanStream] != SV_NULL)
		{
			if (SvHasListenerInStream(s_VoxChan[slot][eChanStream], playerid))
			{
				SvDetachListenerFromStream(s_VoxChan[slot][eChanStream], playerid);
				s_VoxChan[slot][eChanListeners]--;
				Vox_PruneChan(slot);
			}
		}
	}

	// 3. Admin voice cleanup
	if (s_Vox[playerid][eVoxAdminTalking])
	{
		Vox_AdminTalk(playerid, false);
	}
	if (s_VoxAdminStream != SV_NULL && SvHasListenerInStream(s_VoxAdminStream, playerid))
	{
		SvDetachListenerFromStream(s_VoxAdminStream, playerid);
	}

	// 4. Local stream cleanup
	Vox_StopLocalTalk(playerid);
	if (s_Vox[playerid][eVoxLocalStream] != SV_NULL)
	{
		SvDeleteStream(s_Vox[playerid][eVoxLocalStream]);
		s_Vox[playerid][eVoxLocalStream] = SV_NULL;
	}

	static const empty[E_VOX_PLAYER];
	s_Vox[playerid] = empty;
	s_Vox[playerid][eVoxRange] = s_VoxDefaultRange;
	s_Vox[playerid][eVoxMode] = VOX_MODE_NORMAL;
	s_Vox[playerid][eVoxPartner] = INVALID_PLAYER_ID;
	s_Vox[playerid][eVoxCallKeepLocal] = true;

	SvRemoveAllKeys(playerid);
	SvStopRecord(playerid);
	return 1;
}

stock Vox_Shutdown()
{
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (IsPlayerConnected(i))
		{
			Vox_CleanupPlayer(i);
		}
	}

	for (new c = 0; c < VOX_MAX_CHANNELS; c++)
	{
		if (s_VoxChan[c][eChanUsed])
		{
			if (s_VoxChan[c][eChanStream] != SV_NULL)
			{
				SvDeleteStream(s_VoxChan[c][eChanStream]);
				s_VoxChan[c][eChanStream] = SV_NULL;
			}
			s_VoxChan[c][eChanUsed] = false;
			s_VoxChan[c][eChanFreqKey] = 0;
			s_VoxChan[c][eChanLocked] = false;
			s_VoxChan[c][eChanListeners] = 0;
		}
	}

	if (s_VoxAdminStream != SV_NULL)
	{
		SvDeleteStream(s_VoxAdminStream);
		s_VoxAdminStream = SV_NULL;
	}
	if (s_VoxRadioEffect != SV_NULL)
	{
		SvEffectDelete(s_VoxRadioEffect);
		s_VoxRadioEffect = SV_NULL;
	}
	return 1;
}

// ----------------------------------------------------------------------------
// ALS Hooks: Lifecycle & Push-To-Talk Keys
// ----------------------------------------------------------------------------

#if !defined VOX_DISABLE_AUTOCLEANUP

#if defined FILTERSCRIPT
public OnFilterScriptExit()
{
	Vox_Shutdown();

	#if defined Vox_OnFilterScriptExit
		return Vox_OnFilterScriptExit();
	#else
		return 1;
	#endif
}
#if defined _ALS_OnFilterScriptExit
	#undef OnFilterScriptExit
#else
	#define _ALS_OnFilterScriptExit
#endif
#define OnFilterScriptExit Vox_OnFilterScriptExit
#if defined Vox_OnFilterScriptExit
	forward Vox_OnFilterScriptExit();
#endif
#else
public OnGameModeExit()
{
	Vox_Shutdown();

	#if defined Vox_OnGameModeExit
		return Vox_OnGameModeExit();
	#else
		return 1;
	#endif
}
#if defined _ALS_OnGameModeExit
	#undef OnGameModeExit
#else
	#define _ALS_OnGameModeExit
#endif
#define OnGameModeExit Vox_OnGameModeExit
#if defined Vox_OnGameModeExit
	forward Vox_OnGameModeExit();
#endif
#endif

public OnPlayerConnect(playerid)
{
	Vox_InitPlayer(playerid);

	#if defined Vox_OnPlayerConnect
		return Vox_OnPlayerConnect(playerid);
	#else
		return 1;
	#endif
}
#if defined _ALS_OnPlayerConnect
	#undef OnPlayerConnect
#else
	#define _ALS_OnPlayerConnect
#endif
#define OnPlayerConnect Vox_OnPlayerConnect
#if defined Vox_OnPlayerConnect
	forward Vox_OnPlayerConnect(playerid);
#endif

public OnPlayerDisconnect(playerid, reason)
{
	Vox_CleanupPlayer(playerid);

	#if defined Vox_OnPlayerDisconnect
		return Vox_OnPlayerDisconnect(playerid, reason);
	#else
		return 1;
	#endif
}
#if defined _ALS_OnPlayerDisconnect
	#undef OnPlayerDisconnect
#else
	#define _ALS_OnPlayerDisconnect
#endif
#define OnPlayerDisconnect Vox_OnPlayerDisconnect
#if defined Vox_OnPlayerDisconnect
	forward Vox_OnPlayerDisconnect(playerid, reason);
#endif

#endif // !defined VOX_DISABLE_AUTOCLEANUP

#if !defined VOX_DISABLE_KEYHOOKS

public SV_VOID:OnPlayerActivationKeyPress(SV_UINT:playerid, SV_UINT:keyid)
{
	new p = _:playerid;
	new k = _:keyid;

	if (p >= 0 && p < MAX_PLAYERS && !s_Vox[p][eVoxMuted])
	{
		if (k == s_VoxKeys[_:VOX_KEY_LOCAL])
		{
			if (s_Vox[p][eVoxLocal] && !s_Vox[p][eVoxLocalMuted] &&
			    (s_Vox[p][eVoxPartner] == INVALID_PLAYER_ID || s_Vox[p][eVoxCallKeepLocal]) &&
			    s_Vox[p][eVoxLocalStream] != SV_NULL)
			{
				SvAttachSpeakerToStream(s_Vox[p][eVoxLocalStream], p);
				SvStartRecord(p);
				s_Vox[p][eVoxTalking] = true;

				#if !defined VOX_DISABLE_CALLBACKS
					if (funcidx("OnVoxTalk") != -1)
					{
						CallLocalFunction("OnVoxTalk", "ii", p, 1);
					}
				#endif
			}
		}
		else if (k == s_VoxKeys[_:VOX_KEY_RADIO])
		{
			if (s_Vox[p][eVoxRadio])
			{
				Vox_RadioTalk(p, true);
			}
		}
		else if (k == s_VoxKeys[_:VOX_KEY_ADMIN])
		{
			if (s_Vox[p][eVoxAdmin])
			{
				Vox_AdminTalk(p, true);
			}
		}
	}

	#if defined Vox_OnKeyPress
		Vox_OnKeyPress(playerid, keyid);
	#endif
}
#if defined _ALS_OnPlayerActivationKeyPress
	#undef OnPlayerActivationKeyPress
#else
	#define _ALS_OnPlayerActivationKeyPress
#endif
#define OnPlayerActivationKeyPress Vox_OnKeyPress
#if defined Vox_OnKeyPress
	forward SV_VOID:Vox_OnKeyPress(SV_UINT:playerid, SV_UINT:keyid);
#endif

public SV_VOID:OnPlayerActivationKeyRelease(SV_UINT:playerid, SV_UINT:keyid)
{
	new p = _:playerid;
	new k = _:keyid;

	if (p >= 0 && p < MAX_PLAYERS)
	{
		if (k == s_VoxKeys[_:VOX_KEY_LOCAL])
		{
			Vox_StopLocalTalk(p);
		}
		else if (k == s_VoxKeys[_:VOX_KEY_RADIO])
		{
			if (s_Vox[p][eVoxRadioTalking]) Vox_RadioTalk(p, false);
		}
		else if (k == s_VoxKeys[_:VOX_KEY_ADMIN])
		{
			if (s_Vox[p][eVoxAdminTalking]) Vox_AdminTalk(p, false);
		}
	}

	#if defined Vox_OnKeyRelease
		Vox_OnKeyRelease(playerid, keyid);
	#endif
}
#if defined _ALS_OnPlayerActivationKeyRelease
	#undef OnPlayerActivationKeyRelease
#else
	#define _ALS_OnPlayerActivationKeyRelease
#endif
#define OnPlayerActivationKeyRelease Vox_OnKeyRelease
#if defined Vox_OnKeyRelease
	forward SV_VOID:Vox_OnKeyRelease(SV_UINT:playerid, SV_UINT:keyid);
#endif

#endif // !defined VOX_DISABLE_KEYHOOKS

// ----------------------------------------------------------------------------
// Optional v1.0 Backwards-Compatibility Aliases (define VOX_NO_COMPAT to disable)
// ----------------------------------------------------------------------------

#if !defined VOX_NO_COMPAT
	#define Vox_SetLocalVoiceEnabled     Vox_SetLocal
	#define Vox_IsLocalVoiceEnabled      Vox_HasLocal
	#define Vox_SetLocalVoiceDistance    Vox_SetRange
	#define Vox_GetLocalVoiceDistance    Vox_GetRange
	#define Vox_SetDefaultLocalDistance  Vox_SetDefaultRange
	#define Vox_GetDefaultLocalDistance  Vox_GetDefaultRange
	#define Vox_MutePlayerLocal          Vox_MuteLocal
	#define Vox_IsPlayerLocalMuted       Vox_IsLocalMuted
	#define Vox_IsPlayerLocalTalking     Vox_IsTalking
	#define Vox_SetHTEnabled             Vox_SetRadio
	#define Vox_IsHTEnabled              Vox_HasRadio
	#define Vox_SetHTFrequency           Vox_SetFreq
	#define Vox_GetHTFrequency           Vox_GetFreq
	#define Vox_SetHTTransmitting        Vox_RadioTalk
	#define Vox_IsHTTransmitting         Vox_IsRadioTalking
	#define Vox_LockHTFrequency          Vox_LockFreq
	#define Vox_IsHTFrequencyLocked      Vox_IsFreqLocked
	#define Vox_GetHTFrequencyListeners  Vox_CountFreq
	#define Vox_StartPhoneCall           Vox_Call
	#define Vox_EndPhoneCall             Vox_Hangup
	#define Vox_IsInPhoneCall            Vox_InCall
	#define Vox_GetPhoneCallPartner      Vox_GetPartner
	#define Vox_SetPhoneCallMuted        Vox_MuteCall
	#define Vox_IsPhoneCallMuted         Vox_IsCallMuted
	#define Vox_SetAdminVoiceEnabled     Vox_SetAdmin
	#define Vox_IsAdminVoiceEnabled      Vox_IsAdmin
	#define Vox_SetAdminVoiceMode        Vox_AdminTalk
	#define Vox_IsAdminVoiceBroadcasting Vox_IsAdminTalking
	#define Vox_MutePlayerGlobal         Vox_DeafenAdmin
	#define Vox_IsPlayerGlobalMuted      Vox_IsAdminDeafened

	stock bool:Vox_SetLocalKey(key) { return Vox_SetKey(VOX_KEY_LOCAL, key); }
	stock Vox_GetLocalKey()         { return Vox_GetKey(VOX_KEY_LOCAL); }
	stock bool:Vox_SetHTKey(key)    { return Vox_SetKey(VOX_KEY_RADIO, key); }
	stock Vox_GetHTKey()            { return Vox_GetKey(VOX_KEY_RADIO); }
#endif
