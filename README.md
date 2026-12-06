# omp-vox

[![Version](https://img.shields.io/badge/version-2.0.0-blue.svg)](https://github.com/RaihanPrnwd/omp-vox/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-open.mp%20%7C%20SA%3AMP-orange.svg)](https://open.mp)
[![Language](https://img.shields.io/badge/language-Pawn-informational.svg)](https://github.com/pawn-lang/compiler)

**Clean, Fast, Roleplay-Ready Voice Wrapper Include & Filterscript for open.mp & SA:MP** — built on top of [`SampVoice`](https://github.com/AmyrAhmady/sampvoice).

`omp-vox v2.0.0` replaces raw stream management with ultra-short, memorable `Vox_*` functions and `OnVox*` callbacks for Proximity Voice (with Whisper/Normal/Shout/Megaphone presets), Radio/HT channels (with optional walkie-talkie EQ), 1-on-1 Phone Calls, and Global Admin Voice Broadcasts.

---

## What's New & Optimized in v2.0.0

- **Ultra-Short Function & Callback Names:** Refactored verbose v1.0 names into concise, intuitive `Vox_*` and `OnVox*` APIs (10 callbacks consolidated into 7), with built-in v1.0 backwards-compatibility aliases (`#define VOX_NO_COMPAT` to opt out).
- **Zero `O(MAX_PLAYERS)` Connect/Disconnect Loops:** Proximity voice now uses native C++ `SvCreateSLStreamAtPlayer` (Static Local Streams) instead of manually looping over `MAX_PLAYERS` on every connect, disconnect, and voice toggle.
- **Interior-Safe Lightweight Phone Streams:** 1-on-1 phone calls now use `SvCreateGStream` instead of 100 km 3D positional streams — zero 3D math overhead and reliable audio across any interior or virtual world.
- **Packed Player Struct:** Consolidated 16 scattered `[MAX_PLAYERS]` arrays into a single cache-friendly `E_VOX_PLAYER` enum struct with 1-line cleanup.
- **New Roleplay Features:**
  - Built-in voice modes (`VOX_MODE_WHISPER` 4m, `VOX_MODE_NORMAL` 15m, `VOX_MODE_SHOUT` 35m, `VOX_MODE_MEGAPHONE` 65m) + `Vox_CycleMode()`.
  - Global server mute (`Vox_Mute` / `Vox_IsMuted`) integrating `SvMutePlayerEnable` / `SvMutePlayerDisable`.
  - Admin Push-To-Talk key (`[N]` by default) + dynamic runtime key re-binding (`Vox_SetKey`) for already-connected players.
  - Optional Walkie-Talkie Radio EQ audio filter (`Vox_SetRadioEffect`) powered by SampVoice `SvEffectCreateParameq`.
  - Client mic & plugin version checks (`Vox_HasMic`, `Vox_GetVersion`).
  - Leak-free `Vox_Shutdown()` hooked on `OnGameModeExit` / `OnFilterScriptExit` so hot-reloading filterscripts never leaks streams or audio effects.
- **Ready-to-Run Scripts Included:** Standalone [`filterscripts/omp_vox_fs.pwn`](filterscripts/omp_vox_fs.pwn) and full server-side [`examples/gamemode_example.pwn`](examples/gamemode_example.pwn).

---

## Installation

### Method 1: sampctl (Recommended)

```bash
sampctl package install RaihanPrnwd/omp-vox
```

### Method 2: Manual

1. Install the [`SampVoice`](https://github.com/AmyrAhmady/sampvoice) server plugin and `sampvoice.inc`.
2. Copy [`include/omp_vox.inc`](include/omp_vox.inc) into your `include/` (or `qawno/include/`) directory.
3. Include it right after `<sampvoice>`:

```pawn
#include <open.mp>
#include <sampvoice>
#include <omp_vox>
```

---

## Quick Start (Gamemode Example)

See the full runnable demo in [`examples/gamemode_example.pwn`](examples/gamemode_example.pwn).

```pawn
#include <open.mp>
#include <sampvoice>
#include <omp_vox>

public OnGameModeInit()
{
    Vox_LockFreq(911.0, true);     // Persistent Police channel
    Vox_SetRadioEffect(true);      // Walkie-talkie EQ on radio channels
    return 1;
}

public OnPlayerConnect(playerid)
{
    Vox_SetLocal(playerid, true);              // Enable proximity voice (PTT: B)
    Vox_SetMode(playerid, VOX_MODE_NORMAL);    // 15.0m default range
    return 1;
}

public OnVoxTalk(playerid, bool:talking)
{
    if (talking)
    {
        SetPlayerChatBubble(playerid, "[Speaking...]", 0x44DD66FF, Vox_GetRange(playerid), 3000);
    }
    return 1;
}

public OnVoxRange(playerid, Float:range, VOX_MODE:mode)
{
    new name[16], msg[64];
    Vox_GetModeName(mode, name);
    format(msg, sizeof(msg), "[Voice] Mode: %s (%.1fm)", name, range);
    SendClientMessage(playerid, 0x33CCFFFF, msg);
    return 1;
}
```

---

## Standalone Filterscript

Drop [`filterscripts/omp_vox_fs.pwn`](filterscripts/omp_vox_fs.pwn) into your `filterscripts/` directory, compile it, and load it in `config.json` (`side_scripts`) or `server.cfg` (`filterscripts`).

### Built-In Commands

| Command | Access | Description |
|---|---|---|
| `/vox` | Everyone | Show current voice mode, radio frequency, and call status |
| `/vmode` | Everyone | Cycle range (`Whisper` -> `Normal` -> `Shout`, + `Megaphone` for admins) |
| `/radio` | Everyone | Toggle radio (HT) power (hold **`Z`** to talk) |
| `/freq <mhz>` | Everyone | Tune radio frequency (e.g., `/freq 101.5`) |
| `/call <id>` | Everyone | Start a private 1-on-1 voice call |
| `/hangup` | Everyone | End current phone call |
| `/mutecall` | Everyone | Mute/unmute your microphone during a call |
| `/avoice` | RCON Admin | Enable global admin voice broadcast (hold **`N`** to talk) |
| `/vmute <id>` | RCON Admin | Server-wide voice mute/unmute a player |
| `/veffect` | RCON Admin | Toggle walkie-talkie EQ audio filter on radio channels |

### Cross-AMX Remote Bridges (`CallRemoteFunction`)

```pawn
CallRemoteFunction("VoxFS_SetLocal", "ii", playerid, 1);
CallRemoteFunction("VoxFS_SetMode", "ii", playerid, _:VOX_MODE_SHOUT);
CallRemoteFunction("VoxFS_SetRadio", "ii", playerid, 1);
CallRemoteFunction("VoxFS_SetFreq", "if", playerid, 911.0);
CallRemoteFunction("VoxFS_Call", "iii", callerid, targetid, 1);
CallRemoteFunction("VoxFS_Hangup", "i", playerid);
CallRemoteFunction("VoxFS_Mute", "ii", playerid, 1);
CallRemoteFunction("VoxFS_SetAdmin", "ii", playerid, 1);
```

---

## Simplified API Reference

### Local Proximity & Voice Modes
```pawn
bool:Vox_SetLocal(playerid, bool:enable);
bool:Vox_HasLocal(playerid);
bool:Vox_SetRange(playerid, Float:range, VOX_MODE:mode = VOX_MODE_CUSTOM);
Float:Vox_GetRange(playerid);
bool:Vox_SetMode(playerid, VOX_MODE:mode);                   // WHISPER / NORMAL / SHOUT / MEGAPHONE
VOX_MODE:Vox_GetMode(playerid);
VOX_MODE:Vox_CycleMode(playerid, bool:includeMegaphone = false);
Vox_GetModeName(VOX_MODE:mode, output[], size = sizeof(output));
bool:Vox_SetDefaultRange(Float:range);
Float:Vox_GetDefaultRange();
bool:Vox_MuteLocal(playerid, bool:mute);
bool:Vox_IsLocalMuted(playerid);
bool:Vox_IsTalking(playerid);
```

### Radio / Handy Talky (HT)
```pawn
bool:Vox_SetRadio(playerid, bool:enable);
bool:Vox_HasRadio(playerid);
bool:Vox_SetFreq(playerid, Float:freq);
Float:Vox_GetFreq(playerid);
bool:Vox_RadioTalk(playerid, bool:talking);
bool:Vox_IsRadioTalking(playerid);
bool:Vox_LockFreq(Float:freq, bool:locked);
bool:Vox_IsFreqLocked(Float:freq);
Vox_CountFreq(Float:freq);
bool:Vox_SetRadioEffect(bool:enabled);                       // Walkie-talkie EQ filter
bool:Vox_HasRadioEffect();
```

### Phone Calls (1-on-1)
```pawn
bool:Vox_Call(callerid, targetid, bool:keepLocal = true);
bool:Vox_Hangup(playerid);
bool:Vox_InCall(playerid);
Vox_GetPartner(playerid);
bool:Vox_MuteCall(playerid, bool:mute);
bool:Vox_IsCallMuted(playerid);
```

### Admin Broadcast, Global Mute, Keys & Client Info
```pawn
bool:Vox_SetAdmin(playerid, bool:enable);
bool:Vox_IsAdmin(playerid);
bool:Vox_AdminTalk(playerid, bool:talking);
bool:Vox_IsAdminTalking(playerid);
bool:Vox_DeafenAdmin(playerid, bool:deafen);
bool:Vox_IsAdminDeafened(playerid);

bool:Vox_Mute(playerid, bool:mute);                          // Server-wide mute (SvMutePlayerEnable)
bool:Vox_IsMuted(playerid);
bool:Vox_HasMic(playerid);
Vox_GetVersion(playerid);
bool:Vox_SetKey(VOX_KEY:type, key);                          // VOX_KEY_LOCAL / VOX_KEY_RADIO / VOX_KEY_ADMIN
Vox_GetKey(VOX_KEY:type);
```

### Simplified Callbacks
```pawn
forward OnVoxTalk(playerid, bool:talking);
forward OnVoxRange(playerid, Float:range, VOX_MODE:mode);
forward OnVoxFreq(playerid, Float:oldFreq, Float:newFreq);
forward OnVoxRadio(playerid, Float:freq, bool:talking);
forward OnVoxCallStart(callerid, targetid);
forward OnVoxCallEnd(playerid, partnerid);
forward OnVoxAdmin(playerid, bool:talking);
```

---

## Compile-Time Configuration

Define any of these macros **before** `#include <omp_vox>`:

| Macro | Default | Description |
|---|---:|---|
| `VOX_RANGE_WHISPER` | `4.0` | Whisper voice range (meters) |
| `VOX_RANGE_NORMAL` | `15.0` | Normal voice range (meters) |
| `VOX_RANGE_SHOUT` | `35.0` | Shout voice range (meters) |
| `VOX_RANGE_MEGAPHONE` | `65.0` | Megaphone voice range (meters) |
| `VOX_DEFAULT_LOCAL_KEY` | `0x42` (`B`) | Local proximity Push-To-Talk key |
| `VOX_DEFAULT_RADIO_KEY` | `0x5A` (`Z`) | Radio / HT Push-To-Talk key |
| `VOX_DEFAULT_ADMIN_KEY` | `0x4E` (`N`) | Admin broadcast Push-To-Talk key |
| `VOX_MAX_CHANNELS` | `128` | Max simultaneous radio frequency channels |
| `VOX_FREQ_MULTIPLIER` | `10` | Frequency precision (`10` = 0.1 MHz steps) |
| `VOX_DISABLE_CALLBACKS` | *(undefined)* | Define to skip firing `OnVox*` callbacks |
| `VOX_DISABLE_AUTOCLEANUP` | *(undefined)* | Define to disable automatic ALS connect/disconnect/exit hooks |
| `VOX_DISABLE_KEYHOOKS` | *(undefined)* | Define to manage `OnPlayerActivationKeyPress/Release` yourself |
| `VOX_NO_COMPAT` | *(undefined)* | Define to strip v1.0 backwards-compatibility macro aliases |

---

## v1.0 -> v2.0 Migration Map

All v1.0 function names still compile out-of-the-box via compatibility aliases unless `VOX_NO_COMPAT` is defined.

| v1.0 Function | v2.0 Function |
|---|---|
| `Vox_SetLocalVoiceEnabled` / `Vox_IsLocalVoiceEnabled` | `Vox_SetLocal` / `Vox_HasLocal` |
| `Vox_SetLocalVoiceDistance` / `Vox_GetLocalVoiceDistance` | `Vox_SetRange` / `Vox_GetRange` |
| `Vox_MutePlayerLocal` / `Vox_IsPlayerLocalMuted` | `Vox_MuteLocal` / `Vox_IsLocalMuted` |
| `Vox_IsPlayerLocalTalking` | `Vox_IsTalking` |
| `Vox_SetHTEnabled` / `Vox_IsHTEnabled` | `Vox_SetRadio` / `Vox_HasRadio` |
| `Vox_SetHTFrequency` / `Vox_GetHTFrequency` | `Vox_SetFreq` / `Vox_GetFreq` |
| `Vox_SetHTTransmitting` / `Vox_IsHTTransmitting` | `Vox_RadioTalk` / `Vox_IsRadioTalking` |
| `Vox_LockHTFrequency` / `Vox_IsHTFrequencyLocked` | `Vox_LockFreq` / `Vox_IsFreqLocked` |
| `Vox_GetHTFrequencyListeners` | `Vox_CountFreq` |
| `Vox_StartPhoneCall` / `Vox_EndPhoneCall` | `Vox_Call` / `Vox_Hangup` |
| `Vox_IsInPhoneCall` / `Vox_GetPhoneCallPartner` | `Vox_InCall` / `Vox_GetPartner` |
| `Vox_SetPhoneCallMuted` / `Vox_IsPhoneCallMuted` | `Vox_MuteCall` / `Vox_IsCallMuted` |
| `Vox_SetAdminVoiceEnabled` / `Vox_IsAdminVoiceEnabled` | `Vox_SetAdmin` / `Vox_IsAdmin` |
| `Vox_SetAdminVoiceMode` / `Vox_IsAdminVoiceBroadcasting` | `Vox_AdminTalk` / `Vox_IsAdminTalking` |
| `Vox_MutePlayerGlobal` / `Vox_IsPlayerGlobalMuted` | `Vox_DeafenAdmin` / `Vox_IsAdminDeafened` |

---

## Repository Structure

```text
omp-vox/
├── include/
│   └── omp_vox.inc              # Core voice wrapper include (v2.0.0)
├── filterscripts/
│   └── omp_vox_fs.pwn           # Standalone drop-in filterscript + commands & remote bridges
├── examples/
│   └── gamemode_example.pwn     # Complete server-side gamemode integration demo
├── test.pwn                     # Self-check & v1.0 compatibility verification suite
├── pawn.json                    # sampctl package manifest
├── LICENSE                      # MIT License
└── README.md
```

---

## License

[MIT](LICENSE) — Maintained by [RaihanPrnwd](https://github.com/RaihanPrnwd).
