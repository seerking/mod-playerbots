-- Bot affinity & humanized chat system schema (inspired by Tianlan 2026-09 local lightweight design).
-- Note: Server DBC stays enUS, so bot_chat_template.text stores Simplified Chinese directly.

CREATE TABLE IF NOT EXISTS `bot_affinity` (
    `player_guid` INT UNSIGNED NOT NULL COMMENT 'Player character GUID',
    `bot_guid` INT UNSIGNED NOT NULL COMMENT 'Bot character GUID',
    `affinity` INT NOT NULL DEFAULT 0 COMMENT 'Affinity score: <0嫌弃, 0-99陌生, 100-299友善, 300-699信赖, 700+挚友',
    `memory_flags` INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'Bitmask for lightweight shared event memories',
    `last_event` VARCHAR(32) NOT NULL DEFAULT '' COMMENT 'Most recent affinity event tag',
    `last_gift_time` BIGINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'Unix timestamp of last gift sent to player',
    `updated_at` BIGINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'Unix timestamp of last update',
    PRIMARY KEY (`player_guid`, `bot_guid`),
    KEY `idx_bot_guid` (`bot_guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Player-Bot affinity and lightweight memory';

CREATE TABLE IF NOT EXISTS `bot_affinity_gift` (
    `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
    `min_affinity` INT NOT NULL DEFAULT 300 COMMENT 'Minimum affinity required to trigger this gift',
    `item_entry` INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'Item template entry (0 for copper only)',
    `item_count` INT UNSIGNED NOT NULL DEFAULT 1 COMMENT 'Item stack count',
    `money_copper` INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'Gold/silver/copper amount in copper',
    `chance` FLOAT NOT NULL DEFAULT 5.0 COMMENT 'Trigger chance percent (0-100)',
    `cooldown_sec` INT UNSIGNED NOT NULL DEFAULT 86400 COMMENT 'Per player-bot gift cooldown in seconds',
    `enabled` TINYINT UNSIGNED NOT NULL DEFAULT 1,
    PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Configurable gifts from high-affinity bots';

CREATE TABLE IF NOT EXISTS `bot_chat_template` (
    `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
    `scene` VARCHAR(32) NOT NULL COMMENT 'Scenario key (e.g. group_join, wipe_argue, afk_excuse)',
    `affinity_tier` TINYINT UNSIGNED NOT NULL DEFAULT 1 COMMENT '0=嫌弃, 1=陌生, 2=友善, 3=信赖, 4=挚友, 5=通用',
    `class_mask` INT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0=all classes, otherwise bitmask (1<<(class-1))',
    `faction` TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0=both, 1=Alliance, 2=Horde',
    `weight` SMALLINT UNSIGNED NOT NULL DEFAULT 100 COMMENT 'Selection weight',
    `text` VARCHAR(255) NOT NULL COMMENT 'Simplified Chinese chat template with optional {slot} placeholders',
    PRIMARY KEY (`id`),
    KEY `idx_scene_tier` (`scene`, `affinity_tier`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='5000+ humanized bot chat templates';

CREATE TABLE IF NOT EXISTS `bot_chat_slot` (
    `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
    `slot_name` VARCHAR(32) NOT NULL COMMENT 'Placeholder name without braces (e.g. excuse, mood)',
    `value` VARCHAR(64) NOT NULL COMMENT 'Replacement phrase',
    PRIMARY KEY (`id`),
    UNIQUE KEY `uk_slot_value` (`slot_name`, `value`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Slot dictionary for bot_chat_template expansion';

-- Default gift pool (safe consumables and small copper tips)
INSERT IGNORE INTO `bot_affinity_gift` (`id`, `min_affinity`, `item_entry`, `item_count`, `money_copper`, `chance`, `cooldown_sec`, `enabled`) VALUES
(1, 300, 0, 0, 50000, 5.0, 86400, 1),      -- 5g tip
(2, 500, 33447, 5, 0, 6.0, 86400, 1),      -- Runic Healing Potion x5
(3, 500, 33448, 5, 0, 6.0, 86400, 1),      -- Runic Mana Potion x5
(4, 700, 0, 0, 200000, 4.0, 86400, 1),     -- 20g tip
(5, 700, 43015, 2, 0, 5.0, 86400, 1);      -- Fish Feast x2
