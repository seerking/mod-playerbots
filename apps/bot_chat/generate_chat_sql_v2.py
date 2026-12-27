#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""v2: 25 scenes x 5 tiers x 48 real-unique lines + class/faction lines (tier 5).

Fixes v1 padding (punctuation variants): dedupe on punctuation-normalized text.
Reuses v1 SLOTS/SCENE_SPECS cores, adds new scene cores, tier-tone openers/closers,
class-specific lines (class_mask) and faction lines (1=alliance, 2=horde).
"""
import random
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_chat_sql import SLOTS, SCENE_SPECS, RUNTIME_SLOTS  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUT_SQL = ROOT / "data/sql/playerbots/updates/2026_12_26_02_affinity_chat_templates_v2.sql"
PER_TIER = 48

# class masks: warrior1 paladin2 hunter4 rogue8 priest16 dk32 shaman64 mage128 warlock256 druid1024
W, P, H, R, PR, DK, S, M, LK, D = 1, 2, 4, 8, 16, 32, 64, 128, 256, 1024

TIER_OPEN = {
    0: ["啧", "行吧", "先说好", "哼", "凑合吧", "别指望太多"],
    1: ["收到", "好的", "明白", "嗯", "可以", "没问题"],
    2: ["嘿嘿", "好嘞", "来啦", "不错不错", "正好", "走起"],
    3: ["放心", "交给我", "老搭档", "没说的", "包在我身上", "稳的"],
    4: ["死党", "最靠谱的搭档", "等你好久了", "有你在就安心", "咱俩谁跟谁", "必须的"],
}
TIER_CLOSE = {
    0: ["，别拖我后腿", "，打完就散", "，我可没多少耐心", "，就这一次啊", "，别让我后悔组你"],
    1: ["，听指挥就行", "，按节奏来", "，配合一下", "，注意站位", "，稳扎稳打"],
    2: ["，一起加油", "，今天运气不错", "，打完请你喝{drink}", "，心情都变好了", "，这波很舒服"],
    3: ["，有我罩着你", "，咱俩配合没话说", "，尽管冲我跟上", "，信我就对了", "，老搭档的默契"],
    4: ["，为你两肋插刀", "，灭了也陪你重来", "，你指哪我打哪", "，这辈子就认你这个搭档", "，打完去吃{food}"],
}

NEW_CORES = {
    "group_join": ["刚修完装备就被拉进来了", "我天赋刚洗好，正好试试手", "包里药水管够，放心打", "谁指挥？我跟紧大部队", "刚在{zone}发呆，组得正是时候", "输出手法都热乎着呢", "今天目标就一个：不出装备不下线", "我先把增益都刷上", "刚才单刷差点睡着，还是组队热闹", "进组第一件事，先看看谁是大腿"],
    "group_leave": ["我先回主城交任务了", "装备红了两件，得去修修", "今天打得过瘾，见好就收", "我去拍卖行蹲个便宜货", "现实里有点事，先闪人", "背包满了，回去清一清", "下次开组记得第一个喊我", "我去{zone}挖点矿补贴家用", "眼睛有点酸，歇一会儿", "打完收工，回去喝杯{drink}"],
    "greeting": ["在{zone}晃悠半天了", "刚从拍卖行出来，啥也没买着", "今天{zone}人还挺多", "正想找人组队就碰见你", "我刚把日常清完", "这身新装备怎么样，帅不帅", "刚才插旗赢了两把，手正热", "在等战场排队，无聊得很", "你也来{zone}做任务啊", "好久没见你上线了"],
    "pull": ["仇恨稳了再全力输出", "我数三二一就冲", "先清巡逻怪，别引一窝", "治疗蓝满了就开", "这波怪带治疗，先集火它", "卡好视野再拉", "我先上个标记， skull 先打", "别站正面，喷火的", "小怪拉到墙角 A 掉", "开怪前把大招都留好"],
    "focus_fire": ["都打我标记的那个", "先杀治疗怪，别打坦克怪", "转火转火，别恋战", "那个残血的补一刀", "集火一个一个来，别分散", "打断留给读条的", "先把会恐惧的那个弄死", "目标我标了，跟着打", "别 A 了，单点点掉", "谁在打没仇恨的怪，停手"],
    "ot_warn": ["仇恨要溢出了，收着点", "你 OT 了，快停手", "坦克没拉稳，别爆发全开", "怪看你了，快跑两步", "仇恨插件都红了", "先别打，等坦克建仇恨", "你这输出太猛，仇恨表爆了", "OT 了就往坦克身边靠", "假死/消失/冰箱，自己选一个", "再打下去怪就去找治疗了"],
    "combat_cheer": ["这波输出拉满了", "打得漂亮，继续压", "血线稳住，能过", "大招全开，就现在", "这配合，职业队也就这样", "怪快倒了，加把劲", "走位都躲开了，漂亮", "治疗奶量爆炸啊", "这波节奏完美", "冲冲冲，别停"],
    "heal_thanks": ["刚才那口奶救命了", "血线都见底了你给拉回来了", "有你奶我敢站桩输出", "这治疗量，专业", "差点躺地板，谢了", "你这预读太准了", "满血复活，继续干", "奶妈是真大腿", "刚才被集火都没死，全靠你", "回头请你喝{drink}"],
    "need_heal": ["血快没了，奶一口", "我被集火了，救命", "治疗看我一眼", "再不奶我就躺了", "血条闪红了喂", "大招都交了，快奶", "我站你面前了，奶我", "这怪打人太疼了", "奶妈救驾，十万火急", "最后一丝血，奇迹发生吧"],
    "need_res": ["我躺了，谁拉我一下", "地板好凉，救救孩子", "刚才走位失误，拉我起来", "灵魂在跑尸和等复活之间纠结", "谁有复活，赏我一个", "我装备还没修呢就躺了", "拉我起来我还能打", "刚才那波技能没躲开，认了", "复活我，请你吃{food}", "躺尸看你们打，怪不好意思的"],
    "res_thanks": ["复活了，满血再战", "谢了，差点跑尸跑断腿", "起来第一件事先吃个{food}", "这条命是你给的", "刚才躺地板想通了很多", "复活的感觉真好", " buff 重新刷一下", "下次我一定躲技能", "灵魂石/复活，永远的神", "起来了，仇恨我重新拉"],
    "boss_kill": ["{target} 倒了，摸尸体去", "这 Boss 卡了我们好几次，总算过了", "分装备了分装备了", "刚才那波配合绝了", "首杀的感觉，爽", "谁手红谁去摸", "打完这个我能吹一周", "治疗蓝都打空了，险胜", "这掉落要是出我的就完美了", "录像都录下来了，名场面"],
    "loot_hype": ["这掉落，红手啊", "出了出了，我的毕业装", "这属性，香", "roll 点之前先洗手", "这波不亏，血赚", "欧皇附体了这是", "我盯这件装备三周了", "掉率这么低都能出", "这装备穿上输出涨一截", "截图留念，欧气时刻"],
    "loot_roll": ["我 roll 了，听天由命", "求求了让我赢一次", "这点数，非洲人实锤", "roll 之前先拜一拜", "谁都别跟我抢这件", "我需求，我真的需求", "贪婪就好，我不贪心", "这装备对我提升巨大", "roll 输了我就去挖矿", "系统大神眷顾我一次吧"],
    "wipe_sigh": ["灭了，跑尸吧", "这波没打好，复盘一下", "差一点就过了，可惜", "治疗蓝空了，没办法", "刚才谁没躲技能，我不点名了", "灭团是进步的阶梯", "修装备的钱又没了", "这 Boss 有点东西", "再来一次，这次稳点", "全团躺地板，场面壮观"],
    "wipe_argue": ["刚才到底谁引的怪", "打断呢？读条都没人断", "站位太散了，治疗奶不到", "仇恨乱成一锅粥", "我说集火治疗怪，没人听", "这波走位，闭着眼打的吧", "别吵了，先想想怎么过", "输出不够怪我咯", "坦克拉怪节奏太快了", "再灭一次我就下线了"],
    "wipe_comfort": ["没事，灭一次正常", "别灰心，刚才差一点", "调整一下打法再来", "大家都辛苦了，歇口气", "这 Boss 本来就难", "失误难免，下把注意", "我请大家吃{food}，补补状态", "灭团不丢人，放弃才丢人", "刚才那波其实打得不错", "稳住心态，能过的"],
    "afk_excuse": ["刚才{excuse}，不好意思", "我回来了，刚才{excuse}", "挂机一分钟，{excuse}", "刚才不在，{excuse}去了", "抱歉抱歉，{excuse}", "人有三急，{excuse}", "刚才{excuse}，没看到消息", "我闪现了一下，{excuse}", "久等了，{excuse}", "刚才{excuse}，现在全神贯注"],
    "input_lag": ["刚才{lag_reason}", "不是我不躲，{lag_reason}", "技能按了没反应，{lag_reason}", "这延迟，{lag_reason}", "刚才画面卡成幻灯片，{lag_reason}", "我的人物在原地抽搐，{lag_reason}", "网络抽风，{lag_reason}", "差点因为卡顿躺地板，{lag_reason}", "这帧数，{lag_reason}", "重启一下插件，{lag_reason}"],
    "repair_city": ["装备都红了，回城修一下", "先去{zone}修装备再继续", "耐久见底了，打不动了", "修完装备顺便补点药水", "我这身装备再打就碎了", "回城一趟，马上回来", "修理费越来越贵了", "顺便去拍卖行看看", "装备修好输出都高了", "先修装备，磨刀不误砍柴工"],
    "ask_summon_food": ["法师大哥，赏口面包", "谁有{food}，分我一点", "求个召唤，跑图跑累了", "术士拉我一下呗", "包里没吃的了，求投喂", "来个餐桌，大家一起吃", "魔法甜饼来一组", "召唤我，我在{zone}迷路了", "求面包求水，法师是亲人", "谁带了{food}，江湖救急"],
    "level_up": ["升级了，新技能get", "金光一闪，舒服", "离满级又近一步", "这级升得不容易", "新装备能穿了", "升级请大家喝{drink}", "经验条终于满了", "又变强了一点点", "这波任务交得值", "升级了，打本更有底气"],
    "city_idle": ["在{zone}{city_act}，无聊", "主城人好多，卡得慌", "拍卖行逛了三圈啥也没买", "站银行门口看人来人往", "等组队等得花都谢了", "插旗区看大佬打架", "整理背包整理到头大", "在{zone}晒太阳发呆", "邮筒里又是一堆广告信", "主城日常：{city_act}"],
    "affinity_query": ["咱们关系【{tier}】，好感 {affinity}", "查了下，好感度 {affinity}，【{tier}】", "你跟我现在是【{tier}】，{affinity} 点", "好感 {affinity}，档位【{tier}】，继续努力", "当前【{tier}】{affinity}，这数字会涨的", "关系进度【{tier}】，好感 {affinity} 分", "我对你的好感是 {affinity}，【{tier}】", "【{tier}】阶段，好感 {affinity}，不错了", "好感度报告：{affinity} 点，【{tier}】", "咱们【{tier}】了，好感 {affinity}"],
    "gift_give": ["这个送你，别客气", "包里翻到的好东西，给你", "一点心意，收下吧", "这玩意儿我用不上，你拿着", "老搭档专属福利", "送你个小礼物，开心一下", "别推辞，推辞我生气", "这东西配你正好", "算是感谢你一直带我", "礼物虽小，心意到了"],
}

# class-specific lines per scene: (class_mask, text); tier 5 = any affinity
CLASS_LINES = {
    "group_join": [(W, "战士报到，盾牌擦亮了"), (P, "圣骑士来了，祝福管够"), (H, "猎人进组，宝宝也带了"), (M, "法师报到，面包管够"), (PR, "牧师来了，奶量放心"), (D, "小德进组，能奶能打能坦")],
    "group_leave": [(P, "骑士先撤，无敌炉石走起"), (H, "猎人下线，宝宝也累了"), (M, "法师闪人，传送门自己开"), (LK, "术士撤了，恶魔也下班"), (R, "盗贼消失了，别找我"), (DK, "死骑回黑锋要塞了")],
    "greeting": [(M, "法爷在此，要面包吗"), (H, "猎人在{zone}抓宝宝呢"), (W, "战士路过，刚打完插旗"), (S, "萨满在{zone}插图腾玩"), (D, "小德变豹子晒太阳呢"), (LK, "术士在召唤恶魔，别害怕")],
    "pull": [(W, "战士冲锋开怪，跟上"), (P, "圣骑飞盾拉怪，仇恨稳"), (D, "熊坦开怪，爪子痒了"), (DK, "死骑死亡之握拉过来"), (H, "猎人误导坦克，开射"), (M, "法师先羊一个再开")],
    "focus_fire": [(M, "法师集火，火球术伺候"), (H, "猎人标记了，集火这个"), (R, "盗贼闷棍一个，先杀另一个"), (LK, "术士恐惧一个，集火主目标"), (S, "萨满妖术控住，先打没控的"), (PR, "牧师驱散它身上的增益")],
    "ot_warn": [(W, "战士仇恨还没建好，别爆发"), (H, "猎人假死保命，OT 了"), (M, "法师冰箱保命，仇恨太高"), (R, "盗贼消失清仇恨"), (LK, "术士灵魂石绑好，OT 不怕"), (P, "圣骑保护给 OT 的那个")],
    "combat_cheer": [(W, "战士斩杀阶段，收割开始"), (M, "法师嗜血/英勇开了，爆发"), (H, "猎人红人开启，宝宝上"), (DK, "死骑大军召唤，冲"), (S, "萨满嗜血图腾，全体爆发"), (R, "盗贼影分身，输出拉满")],
    "heal_thanks": [(W, "战士血线全靠奶妈抬"), (P, "圣骑自己奶自己都来不及，谢了"), (D, "小德回春挂得及时"), (PR, "牧师盾套得太准了"), (S, "萨满链条奶救全团"), (DK, "死骑灵打回血都赶不上你奶")],
    "need_heal": [(W, "坦克血崩了，奶妈救命"), (M, "法师脆皮求奶，一碰就碎"), (H, "猎人宝宝也快死了，一起奶"), (R, "盗贼残血，奶一口我继续输出"), (LK, "术士分流分过头了，求奶"), (P, "圣骑圣疗交了，快奶我")],
    "need_res": [(PR, "牧师躺了，谁来复活治疗"), (P, "圣骑死了，救赎没人放"), (S, "萨满复生交过了，拉我"), (D, "小德战复没了，等普通复活"), (LK, "术士灵魂石过期了，救命"), (M, "法师躺地板，脆皮的宿命")],
    "res_thanks": [(S, "萨满复生就是方便，谢了"), (D, "小德被战复拉起来了"), (P, "圣骑复活，圣光保佑"), (PR, "牧师起来继续奶全团"), (W, "战士复活，盾牌重新举起"), (H, "猎人起来先召宝宝")],
    "boss_kill": [(W, "战士坦住全程，Boss 倒了"), (M, "法师输出第一，不接受反驳"), (H, "猎人宝宝活到了最后"), (PR, "牧师蓝打空了，值得"), (DK, "死骑大军立功了"), (R, "盗贼偷袭收尾，漂亮")],
    "loot_hype": [(W, "这板甲，战士的梦中情装"), (M, "这法杖，法师毕业了"), (H, "这弓，猎人狂喜"), (P, "这盾牌，圣骑的脸面"), (LK, "这饰品，术士输出起飞"), (D, "这皮甲，小德能穿")],
    "loot_roll": [(W, "板甲我需求，战士优先"), (M, "布甲法师需求，别抢"), (H, "猎人需求一切，懂的都懂"), (R, "匕首盗贼的，谁抢跟谁急"), (PR, "治疗装牧师需求"), (S, "锁甲萨满需求")],
    "wipe_sigh": [(W, "坦克先倒了，灭团没跑"), (PR, "牧师蓝空了，奶不动了"), (M, "法师冰箱交了还是灭"), (H, "猎人假死活下来了，看你们跑尸"), (P, "圣骑无敌炉石，溜了溜了"), (D, "小德战复给了坦克，还是灭")],
    "wipe_argue": [(W, "坦克拉不住怪怪我咯"), (M, "法师没羊住那个怪"), (H, "猎人宝宝引怪了，我的锅"), (PR, "牧师说蓝不够，你们站火里"), (R, "盗贼没打断读条，认了"), (LK, "术士恐惧把怪恐进怪堆了")],
    "wipe_comfort": [(P, "圣骑给大家刷祝福，再来"), (PR, "牧师复活全团，慢慢来"), (S, "萨满插治疗图腾回血"), (D, "小德给全团回春"), (M, "法师搓面包，大家吃点再打"), (W, "战士修好盾牌，继续扛")],
    "afk_excuse": [(H, "猎人刚才去喂宝宝了"), (M, "法师刚才搓面包搓睡着了"), (LK, "术士刚才召唤恶魔失败了"), (D, "小德刚才变豹子挂机了"), (W, "战士刚才去磨剑了"), (PR, "牧师刚才去祷告了")],
    "input_lag": [(M, "法师闪现闪进墙里了，卡的"), (W, "战士冲锋冲过头了，延迟"), (H, "猎人宝宝卡在原地抽搐"), (R, "盗贼潜行被卡出来了"), (D, "小德变身卡住了"), (DK, "死骑死亡之握拉了个寂寞")],
    "repair_city": [(W, "战士板甲修理费最贵"), (P, "圣骑盾牌都裂了"), (H, "猎人弓弦快断了"), (M, "法师法袍破了个洞"), (R, "盗贼匕首卷刃了"), (DK, "死骑符文剑要保养了")],
    "ask_summon_food": [(M, "法师面包管够，自己拿"), (LK, "术士召唤门开了，点一下"), (PR, "牧师求法师面包"), (W, "战士求召唤，腿短跑不动"), (H, "猎人求面包喂宝宝"), (S, "萨满求个餐桌")],
    "level_up": [(W, "战士升级，新斩杀get"), (M, "法师升级，新法术学会了"), (H, "猎人升级，宝宝也长大了"), (DK, "死骑升级，符文更亮了"), (D, "小德升级，新形态解锁"), (P, "圣骑升级，圣光更强了")],
    "city_idle": [(M, "法师在主城卖面包"), (LK, "术士在主城拉人赚钱"), (H, "猎人在主城遛宝宝"), (W, "战士在插旗区守擂"), (PR, "牧师在教堂发呆"), (S, "萨满在主城插图腾占位")],
    "affinity_query": [(W, "战士的好感就是并肩作战"), (M, "法师算了下好感，{affinity} 点"), (H, "猎人跟宝宝的好感都没这么高"), (P, "圣骑以圣光担保，好感 {affinity}"), (D, "小德觉得咱们【{tier}】了"), (LK, "术士拿灵魂石担保，【{tier}】")],
    "gift_give": [(M, "法师送你一组面包，管饱"), (H, "猎人送你点箭，别嫌弃"), (W, "战士送你块矿石，实在"), (PR, "牧师送你个祝福，附带礼物"), (LK, "术士送你灵魂石，保命用"), (D, "小德送你朵花，{zone}采的")],
}

FACTION_LINES = {
    "greeting": [(1, "为了联盟，在{zone}碰见你真好"), (2, "为了部落，{zone}见")],
    "city_idle": [(1, "暴风城今天真热闹"), (2, "奥格瑞玛的风还是这么燥")],
    "boss_kill": [(1, "联盟的荣耀，Boss 倒了"), (2, "部落的力量，拿下")],
    "group_join": [(1, "联盟小队集结完毕"), (2, "部落勇士集结")],
    "level_up": [(1, "为联盟而战，又强了"), (2, "部落的勇士又成长了")],
}

ALLOWED = set(SLOTS) | RUNTIME_SLOTS

def normalize(text):
    return re.sub(r"[。！!？?~～…\s]+$", "", text.strip()).replace("，，", "，")

def validate(text):
    bad = [p for p in re.findall(r"\{([a-z_]+)\}", text) if p not in ALLOWED]
    if bad:
        raise ValueError(f"illegal placeholder {bad} in {text}")
    if len(text) > 250:
        raise ValueError(f"too long: {text}")

def escape_sql(s):
    return s.replace("\\", "\\\\").replace("'", "\\'")

def generate():
    rng = random.Random(20261226)
    templates = []  # (scene,tier,class_mask,faction,weight,text)
    seen = set()
    def add(scene, tier, cm, fac, text):
        text = text.replace("，，", "，").replace("。。", "。")
        key = (scene, tier, cm, fac, normalize(text))
        if key in seen:
            return False
        validate(text)
        seen.add(key)
        templates.append((scene, tier, cm, fac, 100, text))
        return True

    for scene, spec in SCENE_SPECS.items():
        openers, new_cores = spec["openers"], NEW_CORES[scene]
        for tier in range(5):
            cores = spec["cores"][tier]
            cands = []
            for o in openers:
                for c in cores:
                    cands.append(f"{o}，{c}")
            for o in TIER_OPEN[tier]:
                for c in new_cores:
                    cands.append(f"{o}，{c}")
            for c in new_cores:
                for cl in TIER_CLOSE[tier]:
                    cands.append(f"{c}{cl}")
            rng.shuffle(cands)
            # prefer mix: take in shuffled order but cap same-core repeats loosely via dedupe only
            added = 0
            for text in cands:
                if added >= PER_TIER:
                    break
                if add(scene, tier, 0, 0, text):
                    added += 1
            if added < PER_TIER:
                raise RuntimeError(f"{scene} tier {tier} only {added}")
        for cm, text in CLASS_LINES.get(scene, []):
            add(scene, 5, cm, 0, text)
        for fac, text in FACTION_LINES.get(scene, []):
            add(scene, 5, 0, fac, text)
    return templates

def write_sql(templates):
    lines = [
        "-- Auto-generated by apps/bot_chat/generate_chat_sql_v2.py (2026-12-26)",
        f"-- {len(templates)} templates: 25 scenes x 5 tiers x {PER_TIER} + class/faction lines (tier 5).",
        "-- Replaces bot_chat_template and bot_chat_slot only; bot_affinity/gift untouched.",
        "", "SET NAMES utf8mb4;", "",
        "TRUNCATE TABLE `bot_chat_slot`;",
        "TRUNCATE TABLE `bot_chat_template`;", "",
        "INSERT INTO `bot_chat_slot` (`slot_name`, `value`) VALUES",
    ]
    slot_rows = [f"('{escape_sql(k)}', '{escape_sql(v)}')" for k, vs in SLOTS.items() for v in vs]
    lines += [r + (";" if i == len(slot_rows) - 1 else ",") for i, r in enumerate(slot_rows)]
    lines.append("")
    for start in range(0, len(templates), 500):
        chunk = templates[start:start + 500]
        lines.append("INSERT INTO `bot_chat_template` (`scene`, `affinity_tier`, `class_mask`, `faction`, `weight`, `text`) VALUES")
        for i, (scene, tier, cm, fac, w, text) in enumerate(chunk):
            lines.append(f"('{scene}', {tier}, {cm}, {fac}, {w}, '{escape_sql(text)}')" + (";" if i == len(chunk) - 1 else ","))
        lines.append("")
    OUT_SQL.parent.mkdir(parents=True, exist_ok=True)
    OUT_SQL.write_text("\n".join(lines) + "\n", encoding="utf-8")

def main():
    templates = generate()
    write_sql(templates)
    print(f"Generated {len(templates)} templates, {sum(len(v) for v in SLOTS.values())} slots -> {OUT_SQL}")

if __name__ == "__main__":
    main()
