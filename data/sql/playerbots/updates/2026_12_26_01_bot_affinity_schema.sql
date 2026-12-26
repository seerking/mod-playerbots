-- Bot affinity / humanize chat schema (exported from live DB 2026-12-26)
CREATE TABLE IF NOT EXISTS `bot_affinity` (
  `player_guid` int unsigned NOT NULL COMMENT 'Player character GUID',
  `bot_guid` int unsigned NOT NULL COMMENT 'Bot character GUID',
  `affinity` int NOT NULL DEFAULT '0' COMMENT 'Affinity score: <0??, 0-99??, 100-299??, 300-699??, 700+??',
  `memory_flags` int unsigned NOT NULL DEFAULT '0' COMMENT 'Bitmask for lightweight shared event memories',
  `last_event` varchar(32) COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT '' COMMENT 'Most recent affinity event tag',
  `last_gift_time` bigint unsigned NOT NULL DEFAULT '0' COMMENT 'Unix timestamp of last gift sent to player',
  `updated_at` bigint unsigned NOT NULL DEFAULT '0' COMMENT 'Unix timestamp of last update',
  PRIMARY KEY (`player_guid`,`bot_guid`),
  KEY `idx_bot_guid` (`bot_guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Player-Bot affinity and lightweight memory';

CREATE TABLE IF NOT EXISTS `bot_affinity_gift` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `min_affinity` int NOT NULL DEFAULT '300' COMMENT 'Minimum affinity required to trigger this gift',
  `item_entry` int unsigned NOT NULL DEFAULT '0' COMMENT 'Item template entry (0 for copper only)',
  `item_count` int unsigned NOT NULL DEFAULT '1' COMMENT 'Item stack count',
  `money_copper` int unsigned NOT NULL DEFAULT '0' COMMENT 'Gold/silver/copper amount in copper',
  `chance` float NOT NULL DEFAULT '5' COMMENT 'Trigger chance percent (0-100)',
  `cooldown_sec` int unsigned NOT NULL DEFAULT '86400' COMMENT 'Per player-bot gift cooldown in seconds',
  `enabled` tinyint unsigned NOT NULL DEFAULT '1',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Configurable gifts from high-affinity bots';

CREATE TABLE IF NOT EXISTS `bot_chat_template` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `scene` varchar(32) COLLATE utf8mb4_unicode_ci NOT NULL COMMENT 'Scenario key (e.g. group_join, wipe_argue, afk_excuse)',
  `affinity_tier` tinyint unsigned NOT NULL DEFAULT '1' COMMENT '0=??, 1=??, 2=??, 3=??, 4=??, 5=??',
  `class_mask` int unsigned NOT NULL DEFAULT '0' COMMENT '0=all classes, otherwise bitmask (1<<(class-1))',
  `faction` tinyint unsigned NOT NULL DEFAULT '0' COMMENT '0=both, 1=Alliance, 2=Horde',
  `weight` smallint unsigned NOT NULL DEFAULT '100' COMMENT 'Selection weight',
  `text` varchar(255) COLLATE utf8mb4_unicode_ci NOT NULL COMMENT 'Simplified Chinese chat template with optional {slot} placeholders',
  PRIMARY KEY (`id`),
  KEY `idx_scene_tier` (`scene`,`affinity_tier`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='5000+ humanized bot chat templates';

CREATE TABLE IF NOT EXISTS `bot_chat_slot` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `slot_name` varchar(32) COLLATE utf8mb4_unicode_ci NOT NULL COMMENT 'Placeholder name without braces (e.g. excuse, mood)',
  `value` varchar(64) COLLATE utf8mb4_unicode_ci NOT NULL COMMENT 'Replacement phrase',
  PRIMARY KEY (`id`),
  UNIQUE KEY `uk_slot_value` (`slot_name`,`value`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Slot dictionary for bot_chat_template expansion';

