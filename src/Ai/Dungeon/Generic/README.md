# Generic 5-Man Dungeon Strategy Prototype (`dungeon-generic`)

Branch: `feat/dungeon-generic-ai` (based on `mod-playerbots` commit `43b4ac6`, matching `seer-arm`).

## Goals
Extend `mod-playerbots` strictly via new `Strategy` / `Trigger` / `Action` classes (minimal touch to core scheduler) to benchmark Tianlan-style dungeon AI:

1. **Avoid ground hazards / bad auras** (`generic avoid aoe` -> `generic dodge aoe`)
2. **Priority add switching** (`generic priority add` -> `generic switch priority add`)
3. **Healer emergency & dispel** (`generic healer emergency` -> `generic emergency heal`, `generic healer dispel` -> `generic dispel priority`)
4. **Tank face-away & taunt swap** (`generic tank face away` -> `generic turn boss away`, `generic tank taunt swap` -> `generic taunt swap`)

## Target Environment
- Server: `seer-arm` (`aarch64` / `linux/arm64`)
- Docker image: `acore/ac-wotlk-worldserver:local`
- Sandbox build note: compile targeting `linux/arm64` (cross-compile or buildx/QEMU) and archive artifacts in Google Drive.

## Next Steps
- Implement `GenericDungeonTriggers.{h,cpp}`, `GenericDungeonActions.{h,cpp}`, and context headers (`GenericDungeonTriggerContext.h`, `GenericDungeonActionContext.h`).
- Register `dungeon-generic` in `DungeonStrategyContext.h`, `WotlkDungeonTriggerContext.h`, and `WotlkDungeonActionContext.h`.
- Run ARM64 build in sandbox, archive artifact to Google Drive, and update `WOW_SERVER_NOTES.md`.
