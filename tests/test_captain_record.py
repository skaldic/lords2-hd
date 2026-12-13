"""Tests of tools/captain_record.py, on made-up records and on the one the patch's own test writes (record_golden.txt).

    python tests/test_captain_record.py        (tests\\run.ps1 runs it too, when it finds a Python)
"""
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import captain_record as cr   # noqa: E402

RULES = "opts=1,0 weights=2,16,8,13,9,13,22 ai=0 armymax=1500 jen=0 morefigures=0 sieges=0 jengarrison=0 owngarrison=0"
YOU, THEM = 1, 2
YES_BOX, MARCH = "43be6a", "4a6f45"


def army(slot, owner=YOU, name=None, formed=1268, levy=0, home=1, county=1, held=0, **troops):
    men = [troops.get(k, 0) for k in cr.KINDS]
    htype, hmen = troops.get("htype", 0), troops.get("hmen", 0)
    v = [slot, owner, int(owner == YOU), 1, county, home, slot if name is None else name, formed, levy, sum(men) + hmen]
    return dict(zip(cr.FIELDS, v + men + [htype, hmen, 0, held, 0, 0]))


def text(a):
    if a is None:
        return "-"
    return ",".join([str(a[k]) for k in cr.FIELDS[:-1]] + [a["captain"].to_bytes(7, "little").hex()])


def kept(name=5, xp2=0, wins=0, bg=3, traits=(), maimed=False):
    """A captain as the patch keeps it in the 7 bytes (hd/captains.h)."""
    w = 1 | maimed << 2 | xp2 << 6 | wins << 12 | bg << 16 | name << 22
    for i, t in enumerate(traits):
        w |= (cr.TRAITS.index(t) + 1) << (29 + 4 * i)
    return w


def after(a, keep):
    """The army with keep percent of its men, as auto-calc leaves it (0: wiped out)."""
    b = dict(a)
    for k in cr.KINDS + ["hmen"]:
        b[k] = keep * a[k] // 100
    b["total"] = sum(b[k] for k in cr.KINDS) + b["hmen"]
    return b


class Game:
    """Writes record lines as the patch does."""

    def __init__(self):
        self.lines, self.armies, self.y, self.s, self.turn = [], {}, 1268, 1, 1

    def add(self, event, rest="", dated=True):
        self.lines.append(" ".join(x for x in (event, "y=%d s=%d" % (self.y, self.s) if dated else "", rest) if x))

    def list(self, why):
        self.add("list.begin", "why=%s me=1 turn=%d" % (why, self.turn))
        for slot in sorted(self.armies):
            self.add("army", "a=" + text(self.armies[slot]))
        self.add("list.end", "n=%d" % len(self.armies))

    def new(self, *armies):
        self.add("new.begin")
        self.armies = {}
        for a in armies:
            self.raise_(a)
        self.add("new.end", "me=1 turn=%d %s" % (self.turn, RULES))
        self.list("new")

    def season(self):
        self.s, self.y, self.turn = self.s % 4 + 1, self.y + (self.s == 4), self.turn + 1
        self.list("season")

    def raise_(self, a, by="435b52"):
        self.armies[a["slot"]] = a
        self.add("raise", "from=%s in=- lord=%d slot=%d game=%d a=%s" % (by, a["owner"], a["slot"], a["slot"], text(a)))

    def load(self, saved):
        """saved: what snapshot() returned when the save was made."""
        self.armies, self.y, self.s, self.turn = dict(saved[0]), saved[1], saved[2], saved[3]
        self.add("load", "me=1 turn=%d %s" % (self.turn, RULES))
        self.list("load")

    def snapshot(self):
        return dict(self.armies), self.y, self.s, self.turn

    def fight(self, att, deff, assault=0, castle=0, cowner=0, calc=MARCH, q=0, chose=0, winner=None, left=None, retreat=0):
        """A battle between the armies in two slots: calculated (calc: from where), or fought (calc None, with the
        winner and the army each side is left with)."""
        a, d = self.armies[att], self.armies[deff]
        self.add("battle.begin", "from=4a6f00 att=%d def=%d county=4 cowner=%d me=1 ret=1 view=0 both=0 %s"
                 % (att, deff, cowner, RULES))
        self.list("battle")
        if calc:
            win, keep = cr.autocalc(*cr.sides_scores(a, d, [2, 16, 8, 13, 9, 13, 22], assault, castle))
            winner = att if win == "a" else deff
            left = (after(a, keep), after(d, 0)) if win == "a" else (after(a, 0), after(d, keep))
            self.add("calc.in", "from=%s att=%d def=%d county=4 assault=%d castle=%d q=%d chose=%d a=%s d=%s"
                     % (calc, att, deff, assault, castle, q, chose, text(a), text(d)))
            self.add("calc.out", "a=%s d=%s" % (text(left[0]), text(left[1])))
        loser = deff if winner == att else att
        self.add("result.in", "from=4a6f4a flag=%d att=%d def=%d county=4 cowner=%d winner=%d assault=%d castle=%d "
                 "retreat=%d a=%s d=%s" % (0 if calc else 1, att, deff, cowner, winner, assault, castle, retreat,
                                           text(left[0]), text(left[1])))
        self.armies[att], self.armies[deff] = left
        end = {att: left[0], deff: left[1]}
        if not self.armies[loser]["total"]:
            gone = self.armies.pop(loser)
            self.add("remove", "from=4ab601 in=result a=" + text(gone))
            self.add("free", "from=4aa0e1 in=remove slot=%d kind=1 owner=%d a=%s" % (loser, gone["owner"], text(gone)))
            end[loser] = dict(dict.fromkeys(cr.FIELDS, 0), slot=loser)
        self.add("result.out", "a=%s d=%s" % (text(end[att]), text(end[deff])))

    def read(self):
        return cr.Record().read(self.lines)


class Case(unittest.TestCase):
    def clean(self, rec):
        self.assertEqual(rec.bad, [])
        self.assertEqual(rec.problems, [])
        return cr.answers(rec)

    def captain(self, rec, slot):
        return rec.armies[slot].captain


class LineFormat(Case):
    def test_the_fields_are_the_patch_s(self):
        with open(os.path.join(HERE, "..", "hd", "battle_record.h")) as f:
            fields = re.search(r'#define REC_FIELDS "([^"]*)"', f.read()).group(1)
        self.assertEqual(fields.split(","), cr.FIELDS)

    def test_a_line_and_an_army(self):
        event, v = cr.parse("raise y=1267 s=3 from=49bf10 a=1,1,1,1,5,6,7,1267,0,300,100,0,0,80,120,0,0,4,9,0,3,0")
        self.assertEqual((event, v["y"], v["from"]), ("raise", "1267", "49bf10"))
        self.assertRaises(ValueError, cr.army, v["a"])           # without the captain's bytes: the old format
        a = cr.army(v["a"] + ",0100030000000f")
        self.assertEqual(a["captain"], 0x0f000000030001)
        self.assertEqual((a["county"], a["home"], a["name"], a["swords"], a["pikes"], a["htype"], a["hmen"], a["held"]),
                         (5, 6, 7, 80, 120, 4, 9, 3))
        self.assertIsNone(cr.army("-"))
        self.assertIsNone(cr.parse(""))

    def test_what_can_t_be_read_is_reported(self):
        rec = cr.Record().read(["army y=1 s=1 a=1,2,3", "nonsense y=1 s=1", "raise y=1 s=1 stray"])
        self.assertEqual(len(rec.bad), 3)

    def test_windows_line_ends(self):
        g = Game()
        g.new(army(1, swords=80))
        self.clean(cr.Record().read(("\r\n".join(g.lines) + "\r\n").splitlines()))


class AutoCalc(Case):
    def test_strength(self):
        w = [2, 16, 8, 13, 9, 13, 22]
        self.assertEqual(cr.score(army(1, peasants=10, knights=2), w), 20 + 44 + 20)
        self.assertEqual(cr.score(army(1, peasants=10, htype=6, hmen=2), w), 20 + 44 + 20)
        self.assertEqual(cr.score(army(1), w), 1)

    def test_who_wins_and_what_is_kept(self):
        self.assertEqual(cr.autocalc(100, 100), ("a", 10))   # a tie is the attacker's
        self.assertEqual(cr.autocalc(109, 100), ("a", 10))
        self.assertEqual(cr.autocalc(110, 100), ("a", 20))
        self.assertEqual(cr.autocalc(100, 180), ("d", 50))
        self.assertEqual(cr.autocalc(897, 100), ("a", 98))
        self.assertEqual(cr.autocalc(900, 100), ("a", 100))

    def test_a_castle_helps_the_defender_in_an_assault_only(self):
        w = [2, 16, 8, 13, 9, 13, 22]
        a, d = army(1, archers=40), army(2, archers=40)
        self.assertEqual(cr.sides_scores(a, d, w, 0, 4), (540, 540))
        self.assertEqual(cr.sides_scores(a, d, w, 1, 0), (540, 864))
        self.assertEqual(cr.sides_scores(a, d, w, 1, 4), (540, 2160))

    def test_another_result_than_the_game_s_is_a_failed_check(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=50))
        g.fight(1, 2)
        wrong = [re.sub(r"(calc\.out .*a=(\d+,){13})\d+", r"\g<1>1", x) for x in g.lines]
        self.assertNotEqual(wrong, g.lines)
        self.assertTrue(any("auto-calc" in p for p in cr.Record().read(wrong).problems))


class Rules(Case):
    def test_experience_by_the_strength_beaten(self):
        for mine, theirs, xp in ((100, 130, None), (100, 100, 1), (200, 100, 1), (300, 100, 0.5)):
            g = Game()
            g.new(army(1, swords=mine), army(2, THEM, swords=theirs))
            g.fight(1, 2)
            if xp is None:      # you lose: theirs is the captain that gains, 2 for no one
                self.assertEqual(self.captain(g.read(), 2).xp, 1)
            else:
                self.assertEqual(self.captain(g.read(), 1).xp, xp, (mine, theirs))

    def test_beating_a_stronger_army_is_worth_two(self):
        g = Game()
        g.new(army(1, archers=40), army(2, THEM, archers=50, held=3))
        g.fight(1, 2, assault=0, calc=None, winner=1, left=(army(1, archers=30), after(army(2, THEM), 0)))
        rec = g.read()
        self.clean(rec)
        self.assertEqual(self.captain(rec, 1).xp, 2)
        self.assertEqual(self.captain(rec, 1).traits, ["Bold"])

    def test_levels_and_one_trait_a_battle(self):
        self.assertEqual([cr.level(x) for x in (0, 0.5, 1, 3, 5, 8, 10, 12, 15, 40)], [1, 1, 2, 3, 4, 5, 6, 7, 8, 8])
        g = Game()
        g.new(army(1, swords=1000))
        for i in range(6):
            g.raise_(army(2, THEM, name=10 + i, swords=10))
            g.fight(1, 2)
        rec = g.read()
        a = self.clean(rec)
        c = self.captain(rec, 1)
        self.assertEqual((c.xp, c.won(), cr.level(c.xp)), (3.0, 6, 3))   # six weak wins count in full
        self.assertEqual(c.traits, ["Wary"])                             # a trait at level 2; the next at level 4
        self.assertEqual(a["you"]["earned"]["Old campaigner"], 1)
        self.assertEqual(a["you"]["earned"]["Wary"], 6)

    def test_bold_and_wary_exclude_each_other(self):
        g = Game()
        g.new(army(1, archers=40), army(2, THEM, archers=50))
        left = (army(1, archers=40), after(army(2, THEM), 0))
        g.fight(1, 2, calc=None, winner=1, left=left)          # 2: Bold

        def next_one(n, **how):
            g.armies[1] = army(1, archers=40)
            g.raise_(army(2, THEM, name=20 + n, archers=how.pop("archers")))
            g.fight(1, 2, **how)

        g.armies[1] = army(1, archers=40)
        g.raise_(army(2, THEM, name=20, archers=50))
        g.fight(2, 1, calc=None, winner=1, left=(after(g.armies[2], 0), g.armies[1]))   # 4: level 3, none owed
        next_one(1, archers=10)                                # 4.5
        next_one(2, archers=10)                                # 5: level 4, a trait owed, only Wary's condition met
        self.assertEqual(self.captain(g.read(), 1).traits, ["Bold"])
        self.assertEqual(cr.level(self.captain(g.read(), 1).xp), 4)
        next_one(3, archers=10, assault=1)                     # still owed: taken at the next win that allows one
        self.assertEqual(self.captain(g.read(), 1).traits, ["Bold", "Castle taker"])

    def test_background_is_the_largest_kind_and_county_defenders_have_no_captain(self):
        g = Game()
        g.new(army(1, swords=50, pikes=50), army(2, THEM, swords=10, htype=5, hmen=40), army(3, 6, peasants=100),
              army(4, THEM, name=9, peasants=100))
        g.armies[4] = dict(g.armies[4], levy=1)
        g.season()
        rec = g.read()
        self.assertEqual(self.captain(rec, 1).background, "Serjeant-at-arms")
        self.assertEqual(self.captain(rec, 2).background, "Free company captain")
        self.assertIsNone(self.captain(rec, 3))
        self.assertIsNone(self.captain(rec, 4))

    def test_a_join_keeps_the_more_experienced_captain(self):
        g = Game()
        g.new(army(1, swords=100), army(2, swords=200), army(3, THEM, swords=50))
        g.fight(2, 3)
        a, b = g.armies[1], g.armies[2]
        g.add("join.in", "from=4658f0 in=- a=%s b=%s" % (text(a), text(b)))
        joined = army(1, swords=a["swords"] + b["swords"])
        g.add("remove", "from=4aa6a1 in=join a=" + text(b))
        g.add("free", "from=4aa0e1 in=remove slot=2 kind=1 owner=1 a=" + text(b))
        g.add("join.out", "ok=1 a=%s b=%s" % (text(joined), text(dict(dict.fromkeys(cr.FIELDS, 0), slot=2))))
        g.armies = {1: joined}
        g.season()
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(self.captain(rec, 1).won(), 1)
        self.assertEqual([why for _, why in a["you"]["gone"]], ["joined to another army"])
        self.assertEqual(a["you"]["gone"][0][0].won(), 0)
        self.assertEqual(rec.checks["armies gone without a line"], 0)

    def test_a_finished_castle_s_free_archers_count_as_no_captain_when_they_join_its_garrison(self):
        for ok in (1, 0):
            g = Game()
            g.new(army(1, archers=200))
            a, b = g.armies[1], army(2, archers=50)
            g.add("raise", "from=4a5646 in=season lord=1 slot=2 game=2 a=" + text(b))
            g.add("join.in", "from=4a7a89 in=season a=%s b=%s" % (text(a), text(b)))
            if ok:
                joined = army(1, archers=250)
                g.add("remove", "from=4aa6c2 in=join a=" + text(b))
                g.add("free", "from=4aa159 in=remove slot=2 kind=1 owner=1 a=" + text(b))
                g.add("join.out", "ok=1 a=%s b=%s" % (text(joined), text(dict(dict.fromkeys(cr.FIELDS, 0), slot=2))))
                g.armies = {1: joined}
            else:   # refused: the archers stay an army of their own, with a captain
                g.add("join.out", "ok=0 a=%s b=%s" % (text(a), text(b)))
                g.armies = {1: a, 2: b}
            g.season()
            rec = g.read()
            answers = self.clean(rec)
            self.assertEqual(answers["you"]["gone"], [])
            self.assertIsNotNone(self.captain(rec, 1))
            self.assertEqual(sorted(rec.armies), [1] if ok else [1, 2])
            if not ok:
                self.assertIsNotNone(self.captain(rec, 2))

    def reinforcement(self, garrison_county=1):
        """A computer lord's garrison (slot 1), the new army raised to reinforce the castle in county 1 (slot 2),
        and another lord's raise before it gets there."""
        g = Game()
        g.new(army(1, THEM, county=garrison_county, archers=150))
        g.raise_(army(2, THEM, archers=46), by="4a543e")
        g.raise_(army(3, 3, county=9, crossbows=47), by="4a508d")
        return g

    def arrive(self, g, by="4a7a89", ok=1):
        """Slot 2 joins slot 1."""
        a, b = g.armies[1], g.armies[2]
        g.add("join.in", "from=%s in=- a=%s b=%s" % (by, text(a), text(b)))
        if not ok:
            g.add("join.out", "ok=0 a=%s b=%s" % (text(a), text(b)))
            return
        joined = dict(a, archers=a["archers"] + b["archers"], total=a["total"] + b["total"])
        g.add("remove", "from=4aa6c2 in=join a=" + text(b))
        g.add("free", "from=4aa159 in=remove slot=2 kind=1 owner=%d a=%s" % (b["owner"], text(b)))
        g.add("join.out", "ok=1 a=%s b=%s" % (text(joined), text(dict(dict.fromkeys(cr.FIELDS, 0), slot=2))))
        g.armies[1] = joined
        del g.armies[2]

    def computer(self, g):
        """(computer captains counted, how the gone ones ended)"""
        g.season()
        rec = g.read()
        s = self.clean(rec)["computer"]
        self.assertEqual(rec.checks["armies gone without a line"], 0)
        return len(s["captains"]), [why for _, why in s["gone"]]

    def test_a_computer_lord_s_reinforcement_counts_as_no_captain_when_it_reaches_its_garrison(self):
        g = self.reinforcement()
        self.arrive(g)
        self.assertEqual(self.computer(g), (2, []))
        self.assertIsNotNone(self.captain(g.read(), 1))

    def test_a_reinforcement_may_reach_its_garrison_a_season_or_a_load_later(self):
        g = self.reinforcement()
        g.season()
        saved = g.snapshot()
        g.season()
        g.load(saved)
        self.arrive(g)
        self.assertEqual(self.computer(g), (2, []))

    def test_a_reinforcement_that_stays_an_army_keeps_its_captain(self):
        refused = self.reinforcement()
        self.arrive(refused, ok=0)
        self.assertEqual(self.computer(refused), (3, []))
        self.assertEqual(self.computer(self.reinforcement()), (3, []))   # never joins: a castle with no garrison

    def test_a_reinforcement_joining_anything_but_its_garrison_counts(self):
        met = self.reinforcement()
        self.arrive(met, by="4a7200")           # armies meeting on the map
        self.assertEqual(self.computer(met), (3, ["joined to another army"]))
        elsewhere = self.reinforcement(garrison_county=5)
        self.arrive(elsewhere)
        self.assertEqual(self.computer(elsewhere), (3, ["joined to another army"]))

    def test_a_reinforcement_that_has_fought_counts(self):
        g = self.reinforcement()
        g.raise_(army(4, peasants=5))
        g.fight(2, 4)
        self.arrive(g)
        self.assertEqual(self.computer(g), (3, ["joined to another army"]))

    def midbattle(self, att, deff, **end):
        """A campaign saved during the battle of two armies, loaded again, and the battle ended."""
        g = Game()
        g.new(army(1, swords=300), army(2, THEM, swords=100))
        saved = g.snapshot()
        g.load(saved)
        g.fight(att, deff, **end)
        start = next(i for i, x in enumerate(g.lines) if x.startswith("battle.begin"))
        stop = next(i for i, x in enumerate(g.lines) if i > start and x.startswith("list.end"))
        del g.lines[start:stop + 1]          # the battle's beginning and its list were written before the save
        return g

    def test_a_battle_ended_from_a_save_made_during_it_counts(self):
        for end in (dict(calc=YES_BOX, q=9), dict(calc=None, winner=1, left=(army(1, swords=250), army(2, THEM)))):
            rec = self.midbattle(1, 2, **end).read()
            answers = self.clean(rec)
            self.assertEqual(rec.checks["battles ended from a save made during them"], 1)
            self.assertEqual(rec.checks["battles with exactly one result"], 1)
            self.assertEqual(answers["you"]["wins"], {0.5: 1})
            self.assertEqual(self.captain(rec, 1).won(), 1)
            self.assertEqual(len(answers["computer"]["gone"]), 1)

    def test_a_castle_surrendered_from_such_a_save_is_worth_nothing_to_you(self):
        rec = self.midbattle(2, 1, calc=YES_BOX, q=11, chose=2, assault=1, castle=3).read()
        answers = self.clean(rec)
        self.assertEqual(answers["you"]["wins"], {})
        self.assertEqual(answers["you"]["no experience"], 1)

    def test_an_end_without_a_beginning_is_still_a_fault_once_the_map_was_back(self):
        g = Game()
        g.new(army(1, swords=300), army(2, THEM, swords=100))
        g.load(g.snapshot())
        g.season()
        g.fight(1, 2)
        del g.lines[next(i for i, x in enumerate(g.lines) if x.startswith("battle.begin"))]
        self.assertTrue(g.read().problems)

    def test_a_home_county_rewritten_after_the_raise_leaves_it_the_same_army(self):
        g = Game()
        g.new(army(1, swords=100))
        g.raise_(army(2, THEM, county=11, home=11, peasants=54), by="4a5368")
        g.armies[2] = dict(g.armies[2], home=13)
        g.season()
        rec = g.read()
        answers = self.clean(rec)
        self.assertEqual(rec.checks["armies gone without a line"], 0)
        self.assertEqual((len(answers["computer"]["captains"]), answers["computer"]["gone"]), (1, []))

    def test_leaving_a_battle_by_a_yes_box_is_worth_nothing_to_you(self):
        g = Game()
        g.new(army(1, swords=300), army(2, THEM, swords=100))
        g.fight(1, 2, calc=YES_BOX, q=12, chose=1)       # (a stronger army that retreats still "wins" the sum)
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(self.captain(rec, 1).xp, 0)
        self.assertEqual(a["you"]["no experience"], 1)
        self.assertEqual(rec.checks["your retreats and surrenders"], 1)
        g = Game()
        g.new(army(1, swords=300), army(2, THEM, swords=100))
        g.fight(1, 2, calc=YES_BOX, q=9)                 # "Autocalc battle?" answered yes: a win like any other
        self.assertEqual(self.captain(g.read(), 1).xp, 0.5)

    def test_an_assault_thrown_back_with_under_half_left_maims(self):
        for left, maimed in ((29, True), (30, False)):
            g = Game()
            g.new(army(1, swords=60), army(2, THEM, archers=60, held=3))
            g.fight(1, 2, assault=1, calc=None, winner=2, left=(army(1, swords=left), army(2, THEM, archers=60, held=3)))
            rec = g.read()
            self.clean(rec)
            self.assertEqual(self.captain(rec, 1).maimed, maimed)


class Loading(Case):
    def test_a_battle_played_again_counts_once(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=60))
        g.season()
        save = g.snapshot()
        for _ in range(3):
            g.fight(1, 2)
            g.load(save)
        g.fight(1, 2)
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(sum(a["you"]["wins"].values()), 1)
        self.assertEqual(self.captain(rec, 1).won(), 1)
        self.assertEqual(rec.loads["matched exactly"], 3)
        self.assertEqual(len(a["computer"]["captains"]), 1)

    def test_loading_goes_back_several_seasons_and_options_may_have_changed(self):
        g = Game()
        g.new(army(1, swords=100))
        save = g.snapshot()
        g.season()
        g.raise_(army(2, THEM, swords=60))
        g.fight(1, 2)
        g.season()
        g.lines.append("")
        g.armies, g.y, g.s, g.turn = dict(save[0]), save[1], save[2], save[3]
        g.add("load", "me=1 turn=%d %s" % (g.turn, RULES.replace("opts=1,0", "opts=1,1")))
        g.list("load")
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(sum(a["you"]["wins"].values()), 0)
        self.assertEqual(self.captain(rec, 1).won(), 0)
        self.assertEqual(len(rec.roots), 1)

    def test_an_unknown_save_starts_another_campaign_and_both_count(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=60))
        g.fight(1, 2)
        g.load(({1: army(1, name=50, pikes=500)}, 1290, 2, 90))
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(len(rec.roots), 2)
        self.assertEqual(sum(a["you"]["wins"].values()), 1)
        self.assertEqual(len(a["you"]["captains"]), 2)

    def test_going_back_to_the_first_of_two_campaigns(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=60))
        first = g.snapshot()
        g.turn, g.y = 1, 1268
        g.new(army(1, name=7, pikes=100))
        g.load(first)
        g.fight(1, 2)
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(rec.loads["matched exactly"], 1)
        self.assertEqual(sum(a["you"]["wins"].values()), 1)
        self.assertEqual(len(a["you"]["captains"]), 2)

    def test_a_new_campaign_whose_beginning_is_missing_is_still_a_new_one(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=60))
        g.fight(1, 2)
        g.armies, g.turn = {1: army(1, name=7, pikes=100)}, 1
        g.add("new.end", "me=1 turn=1 " + RULES)
        g.list("new")
        rec = g.read()
        a = self.clean(rec)
        self.assertEqual(len(rec.roots), 2)
        self.assertEqual(len(a["you"]["captains"]), 2)
        self.assertEqual(rec.checks["armies gone without a line"], 0)

    def test_a_battle_cut_off_by_a_load_is_not_a_failed_check(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=60))
        save = g.snapshot()
        g.add("battle.begin", "from=4a6f00 att=1 def=2 county=4 cowner=0 me=1 ret=1 view=0 both=0 " + RULES)
        g.list("battle")
        g.load(save)
        rec = g.read()
        self.clean(rec)
        self.assertEqual(rec.checks["battles left unfinished (a load, a new campaign or the game closed)"], 1)

    def test_a_battle_without_a_result_before_the_next_is_a_failed_check(self):
        g = Game()
        g.new(army(1, swords=100), army(2, THEM, swords=60))
        g.add("battle.begin", "from=4a6f00 att=1 def=2 county=4 cowner=0 me=1 ret=1 view=0 both=0 " + RULES)
        g.list("battle")
        g.fight(1, 2)
        self.assertTrue(any("before it had a result" in p for p in g.read().problems))


class ThePatchsCaptains(Case):
    """Records written with [Game] Captains on: the bytes against the rules worked out here."""

    ON = RULES + " captains=1 capxp=0 captraits=0,0,0,0"

    def campaign(self, *armies, rules=None):
        g = Game()
        g.add("new.begin")
        for a in armies:
            g.raise_(a)
        g.add("new.end", "me=1 turn=1 " + (rules or self.ON))
        g.list("new")
        return g

    def two(self):
        return (dict(army(1, swords=100), captain=kept(name=5)),
                dict(army(2, THEM, swords=130), captain=kept(name=9)))

    def test_bytes_as_worked_out_pass(self):
        g = self.campaign(*self.two())
        g.season()
        rec = g.read()
        self.clean(rec)
        self.assertGreater(rec.checks["captain bytes checked"], 0)

    def test_each_wrong_byte_is_a_failed_check(self):
        for wrong in (kept(name=5, xp2=2), kept(name=5, wins=1), kept(name=5, bg=4), kept(name=5, maimed=True),
                      kept(name=5, traits=("Bold",)), kept(name=6), 0):
            g = self.campaign(*self.two())
            g.armies[1] = dict(g.armies[1], captain=wrong)
            g.season()
            self.assertTrue(g.read().problems, hex(wrong))

    def test_county_defenders_have_none(self):
        g = self.campaign(*self.two())
        g.armies[3] = dict(army(3, 3, name=40, levy=1, peasants=80), captain=kept(name=11, bg=0))
        g.season()
        self.assertTrue(any("shouldn't" in p for p in g.read().problems))

    def test_no_two_captains_of_a_lord_share_a_name(self):
        g = self.campaign(dict(army(1, swords=100), captain=kept(name=5)), dict(army(2, swords=90), captain=kept(name=5)))
        g.season()
        self.assertTrue(any("one name" in p for p in g.read().problems))

    def test_a_new_captain_of_yours_starts_as_the_debug_switches_say(self):
        rules = RULES + " captains=1 capxp=5 captraits=6,0,0,0"
        g = self.campaign(rules=rules)
        g.raise_(dict(army(1, swords=100), captain=kept(name=5, xp2=10, traits=("Wary",))))
        g.raise_(dict(army(2, THEM, swords=100), captain=kept(name=9)))
        g.season()
        self.clean(g.read())

    def test_an_older_save_s_captains_are_taken_as_they_are(self):
        g = Game()
        g.armies = {1: dict(army(1, swords=100), captain=kept(name=5, xp2=14, wins=6, bg=4, traits=("Raider",)))}
        g.add("load", "me=1 turn=1 " + self.ON)
        g.list("load")
        rec = g.read()
        self.clean(rec)
        c = self.captain(rec, 1)
        self.assertEqual((c.xp, c.won(), c.background, c.traits), (7.0, 6, "Schiltron master", ["Raider"]))


class TheRecordThePatchWrites(Case):
    """record_golden.txt: what tests/t_record.c's scripted campaign makes the patch write."""

    FILE = "record_golden.txt"

    def setUp(self):
        with open(os.path.join(HERE, self.FILE)) as f:
            self.rec = cr.Record().read(f.read().splitlines())

    def test_it_reads_with_every_check_passing(self):
        self.clean(self.rec)
        self.assertEqual(self.rec.checks["battles with exactly one result"], 5)
        self.assertEqual(self.rec.checks["calculated battles checked"], 4)
        self.assertEqual(self.rec.checks["joins refused"], 1)
        self.assertEqual(self.rec.checks["armies gone without a line"], 0)
        self.assertEqual(self.rec.checks["armies that appeared without a line"], 0)
        self.assertEqual(self.rec.loads["matched exactly"], 1)
        self.assertFalse(any(k.startswith("unknown") for c in self.rec.callers.values() for k in c))

    def test_its_answers(self):
        a = cr.answers(self.rec)
        you, them = a["you"], a["computer"]
        self.assertEqual(dict(a["battles"]), {("calculated", True): 2, ("fought", True): 1, ("calculated", False): 1})
        self.assertEqual(dict(you["wins"]), {0.5: 1, 1: 1})        # the retreat that was loaded over doesn't count
        self.assertEqual(dict(them["wins"]), {1: 2})
        self.assertEqual((len(you["captains"]), len(them["captains"])), (3, 4))
        self.assertEqual(dict(you["taken"]), {"Horse breaker": 1})
        self.assertEqual(dict(them["taken"]), {"Castellan": 1, "Ambusher": 1})
        self.assertEqual((you["maimed"], them["maimed"]), (1, 0))
        self.assertEqual(sum(a["ratios"].values()), 3)
        self.assertIn("CHECKS FAILED: 0", cr.report(self.rec))


class TheRecordThePatchWritesWithCaptains(Case):
    """record_captains_golden.txt: the same campaign with the patch's captains on. Its bytes are what the patch's own C
    rules made of the battles; the rules here must come to the same."""

    def test_the_patch_s_captains_are_the_ones_worked_out_here(self):
        with open(os.path.join(HERE, "record_captains_golden.txt")) as f:
            rec = cr.Record().read(f.read().splitlines())
        self.clean(rec)
        self.assertGreater(rec.checks["captain bytes checked"], 40)
        a = cr.answers(rec)
        self.assertEqual(dict(a["computer"]["taken"]), {"Castellan": 1, "Ambusher": 1})
        self.assertEqual(dict(a["you"]["taken"]), {})          # (the patch offers you no trait yet)
        self.assertEqual(a["you"]["maimed"], 1)


if __name__ == "__main__":
    unittest.main()
