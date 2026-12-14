"""Reads the patch's battle record (lords2hd-record.txt, [Debug] BattleRecord=1) and applies the army captain rules.

    python tools/captain_record.py <path to lords2hd-record.txt>

It reads only that file. The record holds raw facts (hd/battle_record.h writes it); every rule is applied here, so
changing a rule needs no new battles. The rules are the draft of 5 December 2026: every lord's army has a captain;
where the player would get a box, the no-box answer is taken (the largest troop kind, the first trait offered, the
more experienced captain on a join, the first half on a split).

Loading a save turns time back. Each load is matched to the earlier moment with the same season, turn and armies, and
what happened after that moment is dropped, so a battle played again is counted once.

It also checks the reading of the game's code the record rests on (see "Checks" in the output).

With the patch's captains on ([Game] Captains=1; the rules lines say captains=1) each army line also carries the 7 bytes
the patch keeps its captain in. They are compared with what is worked out here: background, experience, battles won,
traits and the maimed mark, one captain for every lord's army and none for county defenders, no name twice for a lord,
and a name that changes only on a join. A difference is a failed check. A captain first seen in a list (an older save,
a campaign not begun in this record) is taken as the bytes have it. What you pick in a box of the patch's (a
background, a trait, which captain leads, which half) is a cap.* line, applied to that working; your own captain takes
a trait only so.
"""
import copy
import sys
from collections import Counter

FIELDS = ("slot owner human kind county home name formed levy total peasants crossbows maces swords pikes archers "
          "knights htype hmen hcompany held besieging captain").split()
KINDS = "peasants crossbows maces swords pikes archers knights".split()   # the game's troop kinds, in its order
BACKGROUNDS = ("Reeve of the levy", "Pavise captain", "Mace captain", "Serjeant-at-arms", "Schiltron master",
               "Master bowman", "Banneret", "Free company captain")
LEVELS = (0, 1, 3, 5, 8, 10, 12, 15)   # total experience for levels 1 to 8
TRAITS = ("Castle taker", "Castellan", "Bold", "Horse breaker", "Stubborn", "Wary", "Ambusher", "Raider",
          "Old campaigner")             # in the order they are offered
# the game's auto-calc: the defender's castle (percent), and what the winner keeps under each ratio (percent)
CASTLE = (160, 200, 250, 320, 400)
KEEP = ((110, 10), (130, 20), (160, 30), (180, 40), (220, 50), (270, 65), (360, 80), (500, 90), (700, 95), (900, 98))
EDGES = (2, 5, 10)
# which of the game's functions a from= address is in: (start, end, what)
CALLERS = (
    (0x4296b5, 0x429800, "a unit reaching a county (not an army)"),
    (0x435b4d, 0x435c89, "your army-raising screen"),
    (0x437535, 0x4376bb, "leaving a castle (no room outside)"),
    (0x437fd7, 0x438100, "a split"),
    (0x438681, 0x43893c, "disbanding an army"),
    (0x43b622, 0x43b681, "\"calculate\" before a battle"),
    (0x43be65, 0x43bee6, "a yes box during a battle (auto-calc, retreat, surrender)"),
    (0x447c99, 0x447cce, "a multiplayer message"),
    (0x447d72, 0x447db0, "a multiplayer message"),
    (0x465486, 0x465622, "a unit arriving (under 30 men)"),
    (0x4658c1, 0x465d28, "units meeting on the map"),
    (0x49bd99, 0x49c995, "a new campaign's starting armies"),
    (0x49cf20, 0x49d1e0, "a lord knocked out"),
    (0x4a5003, 0x4a50ae, "a computer lord raising"),
    (0x4a50ae, 0x4a5389, "county defenders or a computer lord raising"),
    (0x4a5389, 0x4a545f, "a computer lord raising for a garrison"),
    (0x4a551b, 0x4a5667, "archers for a finished castle"),
    (0x4a6c68, 0x4a7158, "an army marching into a county"),
    (0x4a7158, 0x4a72fe, "an army meeting an army"),
    (0x4a79a3, 0x4a8000, "an army arriving at a castle"),
    (0x4a8aab, 0x4a8d9c, "an assault on a castle"),
    (0x4aa039, 0x4aa181, "an army removed"),
    (0x4aa181, 0x4aa6ca, "a join"),
    (0x4ab383, 0x4aba5a, "a battle's result"),
    (0x4aba5a, 0x4abb36, "county defenders sent home"),
    (0x4ace5e, 0x4ad0e8, "an army starving or deserting"),
    (0x4ad230, 0x4ad316, "a hired company leaving"),
    (0x4ad316, 0x4ad39a, "all of a lord's armies disbanded"),
    (0x4ad39a, 0x4ad426, "the game tidying its armies"),
)
YES_BOX = (0x43be65, 0x43bee6)
Q_RETREAT = (11, 12)   # "Surrender castle?", "Retreat from field?"


def caller(address):
    n = int(address, 16)
    for start, end, what in CALLERS:
        if start <= n < end:
            return what
    return "unknown (%s)" % address


def army(text):
    """One army's numbers as a dict, or None ("-": no such slot)."""
    if text is None or text == "-":
        return None
    v = text.split(",")
    if len(v) != len(FIELDS):
        raise ValueError("an army with %d numbers" % len(v))
    if len(v[-1]) != 14:
        raise ValueError("an army's captain bytes: " + v[-1])
    a = dict(zip(FIELDS, [int(x) for x in v[:-1]]))
    a["captain"] = int.from_bytes(bytes.fromhex(v[-1]), "little")   # as one number (hd/captains.h)
    return a


def captain_bytes(a):
    """The captain the patch keeps in an army's record, or None."""
    w = a["captain"]
    if w & 3 != 1:
        return None
    return {"maimed": bool(w >> 2 & 1), "xp2": w >> 6 & 63, "wins": w >> 12 & 15, "bg": w >> 16 & 7, "name": w >> 22 & 127,
            "traits": [TRAITS[t - 1] for t in (w >> (29 + 4 * i) & 15 for i in range(4)) if 1 <= t <= len(TRAITS)]}


def parse(line):
    """(event, {key: value text}) of one line, or None for an empty one."""
    parts = line.split()
    if not parts:
        return None
    values = {}
    for p in parts[1:]:
        key, eq, value = p.partition("=")
        if not eq:
            raise ValueError("no = in " + p)
        values[key] = value
    return parts[0], values


def men(a):
    return tuple(a[k] for k in KINDS) + (a["htype"], a["hmen"])


def total_men(a):
    return sum(a[k] for k in KINDS) + a["hmen"]


def score(a, weights):
    """The game's army strength (FUN_004ab2aa)."""
    s = sum(a[k] * weights[i] for i, k in enumerate(KINDS))
    if a["hmen"]:
        s += weights[a["htype"]] * a["hmen"]
    return 1 if s < 1 else s + 20


def sides_scores(att, deff, weights, assault, castle):
    sa, sd = score(att, weights), score(deff, weights)
    if assault:
        sd = CASTLE[castle if 0 <= castle <= 4 else 4] * sd // 100
    return sa, sd


def autocalc(sa, sd):
    """("a" or "d" wins, the percent of its men the winner keeps), as FUN_004aad07: a tie is the attacker's."""
    ratio = sd * 100 // sa if sa < sd else (sa * 100 // sd if sd else 0)
    keep = 100
    for under, k in KEEP:
        if ratio < under:
            keep = k
            break
    return ("d" if sa < sd else "a"), keep


def level(xp):
    return max(i + 1 for i, need in enumerate(LEVELS) if xp >= need)


def background(a):
    """The no-box answer: the largest troop kind, hired men a kind of their own; ties go to the first."""
    counts = [a[k] for k in KINDS] + [a["hmen"]]
    return BACKGROUNDS[counts.index(max(counts))]


def side_of(a):
    return "you" if a["human"] else "computer"


def key_of(a):
    """What tells an army from another that had its slot (not its home county: the game rewrites that one right after a
    computer lord raises an army)."""
    return a["owner"], a["name"], a["formed"]


def lords(a):
    return 1 <= a["owner"] <= 5


class Captain:
    def __init__(self, a):
        self.side = side_of(a)
        self.background = background(a)
        self.xp = 0.0
        self.wins = Counter()   # {2: n, 1: n, 0.5: n}
        self.traits = []
        self.maimed = False
        self.before = 0         # battles won before the record saw this captain
        self.name = None        # the patch's number of the name, once seen
        self.adopt = True       # first seen in a list: taken as the patch's bytes have it
        self.fresh = False      # raised here: a new captain of yours starts as the debug switches say

    def won(self):
        return self.before + sum(self.wins.values())


class Army:
    def __init__(self, a):
        self.data = dict(a)
        self.captain = Captain(a) if lords(a) and a["levy"] != 1 else None
        self.reinforcing = None   # the county whose garrison a computer lord raised it for, until it fights

    def update(self, a):
        self.data = dict(a)
        if a["levy"] == 1:   # the county's own defenders, marked after they are raised
            self.captain = None


class Node:
    """A moment of one campaign: what the armies were, and what happened on the way to it."""

    def __init__(self, parent, armies, when, options, facts, order):
        self.parent, self.armies, self.when, self.facts, self.order = parent, armies, when, facts, order
        self.options = options
        self.live = None    # the child the campaign went on from
        self.capon = False  # the patch's captains were on


class Record:
    def __init__(self):
        self.nodes, self.roots = [], []
        self.node = None
        self.armies = {}           # slot: Army, now
        self.facts = []            # what happened since the last node
        self.when = None           # (year, season, turn, player) of the last list
        self.options = None        # the campaign's options as last written (they may change during play)
        self.battle = None         # the battle open now
        self.loaded = None         # the armies of a loaded save, until anything but a battle's end follows
        self.weights = None        # the auto-calc weights as last written with the options
        self.list = None           # the list being read: (why, {slot: army})
        self.starting = False      # between new.begin and new.end
        self.join = None
        self.dropped = {}          # slot: (the captain the last join there kept, the other)
        self.topup = None          # the slot of the free archers just raised for a finished castle
        self.capon = None           # the patch's captains are on (None: the rules aren't written yet)
        self.capxp, self.captraits = 0, []
        self.lines = Counter()
        self.bad = []              # lines that couldn't be read
        self.problems = []         # failed checks
        self.checks = Counter()
        self.callers = {"raise": Counter(), "remove": Counter(), "free": Counter(), "calc": Counter()}
        self.loads = Counter()

    # ---- the tree of moments ----
    def commit(self):
        n = Node(self.node, copy.deepcopy(self.armies), self.when, self.options, self.facts, len(self.nodes))
        n.capon = bool(self.capon)
        if self.node is None:
            self.roots.append(n)
        else:
            self.node.live = n
        self.nodes.append(n)
        self.node, self.facts = n, []

    def new_root(self):
        if self.facts:
            self.commit()
        self.node, self.armies, self.facts, self.when = None, {}, [], None

    def rewind(self, loaded, when):
        """Goes back to the moment a loaded save was made at, as near as the armies tell."""
        if self.facts:
            self.commit()
        best, best_rank = None, None
        for n in self.nodes:
            if n.when != when:
                continue
            same_key = sum(1 for s, a in loaded.items() if s in n.armies and key_of(n.armies[s].data) == key_of(a))
            exact = len(loaded) == len(n.armies) == same_key and all(men(n.armies[s].data) == men(a) for s, a in loaded.items())
            most = max(len(loaded), len(n.armies))
            if not exact and (not most or 2 * same_key < most):
                continue
            alike = sum(1 for s, a in loaded.items() if s in n.armies and n.armies[s].data == a)
            near = sum(1 for s, a in loaded.items() if s in n.armies and men(n.armies[s].data) == men(a))
            rank = (exact, same_key - (most - same_key), near, alike, n.options == self.options, n.order)
            if best_rank is None or rank > best_rank:
                best, best_rank = n, rank
        if best is None:
            self.loads["no earlier moment (a campaign first seen here)"] += 1
            self.node, self.armies, self.facts, self.when = None, {}, [], when
            return False
        self.loads["matched exactly" if best_rank[0] else "matched nearly"] += 1
        p = best
        while p.parent is not None:     # the campaign goes on from here: the way to it counts
            p.parent.live = p
            p = p.parent
        best.live = None
        self.node, self.armies, self.facts, self.when = best, copy.deepcopy(best.armies), [], best.when
        if self.capon and not best.capon:      # switched on since: the patch gave new captains at this load
            for x in self.armies.values():
                if x.captain:
                    x.captain.adopt, x.captain.fresh = True, False
        return True

    def kept(self):
        """(the facts of every moment that still happened, the armies alive at each campaign's end)"""
        facts, alive = [], []
        for root in self.roots:
            n = root
            while True:
                facts.extend(n.facts)
                if n.live is None:
                    break
                n = n.live
            armies = self.armies if n is self.node else n.armies
            alive.extend(x.captain for x in armies.values() if x.captain)
        facts.extend(self.facts)
        return facts, alive

    # ---- the patch's captains ----
    def rules(self, v):
        self.capon = v.get("captains") == "1"
        self.capxp = int(v.get("capxp", 0))
        self.captraits = [TRAITS[t - 1] for t in (int(x) for x in v.get("captraits", "0").split(",")) if 1 <= t <= len(TRAITS)]

    def settle(self, c):
        """A new captain of yours starts as the debug switches say."""
        if c.fresh and self.capon is not None:
            c.fresh = False
            if self.capon and c.side == "you":
                c.xp += max(0.0, min(31.5, self.capxp))
                c.traits = list(self.captraits)

    def check_captains(self, n):
        """Every army's bytes against what is worked out here."""
        if not self.capon:
            return
        names = {}
        for slot, x in sorted(self.armies.items()):
            a, c = x.data, x.captain
            got = captain_bytes(a)
            where = "line %d: the army in slot %d (lord %d)" % (n, slot, a["owner"])
            if c is None:
                if got:
                    self.problems.append("%s has a captain and shouldn't" % where)
                continue
            if got is None:
                self.problems.append("%s has no captain" % where)
                continue
            self.settle(c)
            if c.adopt:
                c.adopt = False
                c.background, c.xp, c.before = BACKGROUNDS[got["bg"]], got["xp2"] / 2, got["wins"] - sum(c.wins.values())
                c.traits, c.maimed, c.name = list(got["traits"]), got["maimed"], got["name"]
                self.checks["captains taken as the patch has them"] += 1
            if c.name is None:
                c.name = got["name"]
            want = (c.background, int(min(63, c.xp * 2)), min(15, c.won()), sorted(c.traits), c.maimed, c.name)
            have = (BACKGROUNDS[got["bg"]], got["xp2"], got["wins"], sorted(got["traits"]), got["maimed"], got["name"])
            self.checks["captain bytes checked"] += 1
            if want != have:
                parts = ("background", "half points", "battles won", "traits", "maimed", "name")
                self.problems.append("%s: captain differs: %s" % (where, "; ".join(
                    "%s %s, worked out %s" % (p, h, w) for p, w, h in zip(parts, want, have) if w != h)))
                c.background, c.xp, c.before = have[0], have[1] / 2, have[2] - sum(c.wins.values())   # (said once)
                c.traits, c.maimed, c.name = list(got["traits"]), have[4], have[5]
            names.setdefault((a["owner"], got["name"]), []).append(slot)
        for (owner, _), slots in sorted(names.items()):
            if len(slots) > 1:
                self.problems.append("line %d: lord %d has two captains of one name (slots %s)" % (n, owner, slots))

    # ---- armies ----
    def end_army(self, slot, why):
        x = self.armies.pop(slot, None)
        if x and x.captain:
            self.facts.append(("ended", x.captain, why))

    def see(self, a, strange=None, raised=False):
        """An army's numbers as a line gives them. strange: count it if the army wasn't known. raised: a new army."""
        if a is None or a["kind"] != 1 or not a["owner"]:
            return None
        slot = a["slot"]
        x = self.armies.get(slot)
        if x and key_of(x.data) == key_of(a):
            x.update(a)
            return x
        if x:
            self.checks["armies gone without a line"] += 1
            self.end_army(slot, "gone without a line")
        if strange:
            self.checks[strange] += 1
        x = self.armies[slot] = Army(a)
        if x.captain and raised:
            x.captain.adopt, x.captain.fresh = False, True
            self.settle(x.captain)
        return x

    def end_list(self, why, listed):
        if why == "load":
            matched = self.rewind(listed, self.when_next)
            for slot in [s for s in self.armies if s not in listed]:
                self.end_army(slot, "not in the loaded save")
            for a in listed.values():
                self.see(a, "armies in a loaded save the matched moment didn't have" if matched else None)
            self.when = self.when_next
        else:
            self.when = self.when_next
            for slot in [s for s in self.armies if s not in listed]:
                self.checks["armies gone without a line"] += 1
                self.end_army(slot, "gone without a line")
            for a in listed.values():
                self.see(a, "armies that appeared without a line" if why in ("season", "battle") and self.node else None)
        if why == "battle" and self.battle is not None:
            self.battle["pre"] = {s: dict(a) for s, a in listed.items()}
        self.loaded = listed if why == "load" else None
        self.commit()

    # ---- battles ----
    def close_battle(self, interrupted):
        b, self.battle = self.battle, None
        if b is None:
            return
        if b["results"] == 0:
            if interrupted:
                self.checks["battles left unfinished (a load, a new campaign or the game closed)"] += 1
            else:
                self.problems.append("line %d: a battle began and another began before it had a result" % b["line"])
        elif b["results"] > 1:
            self.problems.append("line %d: a battle with %d results" % (b["line"], b["results"]))
        else:
            self.checks["battles with exactly one result"] += 1

    def resume(self, n, v):
        """A save made during a battle: loading it goes straight back into the battle, so no beginning is written. The
        save's army list is the armies as the battle began, and the first line of its end names the two."""
        att, deff = int(v["att"]), int(v["def"])
        if self.battle is not None or self.loaded is None or att not in self.loaded or deff not in self.loaded:
            return
        self.battle = {"line": n, "att": att, "def": deff, "cowner": None, "weights": self.weights, "results": 0,
                       "pre": {s: dict(a) for s, a in self.loaded.items()}}
        self.checks["battles ended from a save made during them"] += 1

    def check_calc(self, b, c, out):
        weights, assault, castle = b["weights"], c["assault"], c["castle"]
        a, d = c["a"], c["d"]
        if a is None or d is None or out["a"] is None or out["d"] is None:
            return
        win, keep = autocalc(*sides_scores(a, d, weights, assault, castle))
        w, wout, lout = (a, out["a"], out["d"]) if win == "a" else (d, out["d"], out["a"])
        want = [keep * w[k] // 100 for k in KINDS] + [keep * w["hmen"] // 100]
        got = [wout[k] for k in KINDS] + [wout["hmen"]]
        lost = sum(lout[k] for k in KINDS)
        c["winner"] = a["slot"] if win == "a" else d["slot"]
        self.checks["calculated battles checked"] += 1
        if want != got or lost or wout["total"] != sum(want):
            self.problems.append("line %d: auto-calc worked out here (%s wins, keeps %d%%: %s) isn't the game's (%s, "
                                 "loser has %d men)" % (c["line"], "attacker" if win == "a" else "defender", keep, want, got, lost))

    def result(self, n, v):
        b = self.battle
        att, deff = int(v["att"]), int(v["def"])
        if b is None or (b["att"], b["def"]) != (att, deff):
            self.problems.append("line %d: a result with no battle begun for it" % n)
            return
        b["results"] += 1
        if b["results"] > 1:
            return
        if b["cowner"] is None:       # (a battle loaded from a save: only its end says whose county it was)
            b["cowner"] = int(v["cowner"])
        pre = b.get("pre", {})
        if att not in pre or deff not in pre:
            self.problems.append("line %d: the battle's armies are not in its army list" % n)
            return
        winner, assault, castle = int(v["winner"]), int(v["assault"]), int(v["castle"])
        if winner not in (att, deff):
            self.problems.append("line %d: the winner %d is neither side" % (n, winner))
            return
        loser = deff if winner == att else att
        for slot in (att, deff):
            if slot in self.armies:
                self.armies[slot].reinforcing = None    # an army with a battle behind it keeps its captain's count
        post = {att: army(v.get("a")), deff: army(v.get("d"))}
        calc = b.get("calc")
        weights = b["weights"]
        if calc and "winner" in calc and calc["winner"] != winner:
            self.problems.append("line %d: the winner is not the one auto-calc gives" % n)
        if int(v["retreat"]) == 1:
            self.checks["results with the retreat flag"] += 1
            if pre[loser]["human"]:
                self.problems.append("line %d: the retreat flag on your army (taken to be the computer's only)" % n)
        quit_by_you = bool(calc) and YES_BOX[0] <= int(calc["from"], 16) < YES_BOX[1] and calc["q"] in Q_RETREAT
        if calc and YES_BOX[0] <= int(calc["from"], 16) < YES_BOX[1]:
            if quit_by_you:
                self.checks["your retreats and surrenders"] += 1
                if calc["chose"] != (2 if calc["q"] == 11 else 1):
                    self.problems.append("line %d: question %d but the game's retreat mark is %d" % (n, calc["q"], calc["chose"]))
            same = all(calc[k] and men(calc[k]) == men(pre[s]) for k, s in (("a", att), ("d", deff)))
            self.checks["quit battles calculated on the numbers from before the fight" if same else
                        "quit battles calculated on OTHER numbers"] += 1
            if not same:
                self.problems.append("line %d: a battle left by a yes box was calculated on other numbers than it began with" % n)
        sa, sd = sides_scores(pre[att], pre[deff], weights, assault, castle)
        s = {att: sa, deff: sd}
        kind = "calculated" if calc else "fought"
        mine = any(pre[x]["human"] for x in (att, deff))
        self.facts.append(("battle", kind, mine))
        if calc:
            c_att, c_def = calc["a"], calc["d"]
            if c_att and c_def:
                scores = sides_scores(c_att, c_def, weights, calc["assault"], calc["castle"])
                captains = [self.armies.get(x) and self.armies[x].captain for x in (att, deff)]
                sides = [captains[i] and captains[i].side for i in (0, 1)]
                self.facts.append(("calc", scores, sides))
        ax = self.armies.get(winner)
        if ax and ax.captain:
            self.settle(ax.captain)
            self.win(ax.captain, b, pre, post, winner, loser, att, assault, s, quit_by_you and pre[winner]["human"])
        # a thrown-back assault is judged when the result is applied
        lx = self.armies.get(loser)
        if not calc and assault and loser == att and lx and lx.captain:
            b["thrown"] = (att, key_of(pre[att]), total_men(pre[att]))

    def win(self, cap, b, pre, post, winner, loser, att, assault, s, quit):
        if quit:
            self.facts.append(("no experience", cap.side, "you retreated or surrendered"))
            return
        mine, enemy = s[winner], s[loser]
        xp = 2 if enemy > mine else 1 if 2 * enemy >= mine else 0.5
        cap.xp += xp
        cap.wins[xp] += 1
        w, l = pre[winner], pre[loser]
        before, after = total_men(w), total_men(post[winner]) if post[winner] else 0
        knights = l["knights"] + (l["hmen"] if l["htype"] == 6 else 0)
        attacking = winner == att
        earned = [t for t, yes in zip(TRAITS, (
            attacking and assault,
            not attacking and assault,
            attacking and enemy > mine,
            total_men(l) > 0 and 5 * knights >= total_men(l),
            4 * after <= before,
            3 * after >= 2 * before,
            attacking and 2 * enemy >= mine and 4 * enemy < 3 * mine,
            attacking and b["cowner"] not in (0, w["owner"]),
            cap.won() >= 6)) if yes]
        self.facts.append(("win", cap.side, xp, earned))
        if level(cap.xp) // 2 - len(cap.traits) > 0 and not (self.capon and cap.side == "you"):   # (yours: a cap.trait line)
            offer = [t for t in earned if t not in cap.traits
                     and not (t == "Bold" and "Wary" in cap.traits) and not (t == "Wary" and "Bold" in cap.traits)]
            if offer:
                cap.traits.append(offer[0])
                self.facts.append(("trait", cap.side, offer[0]))

    def result_out(self, v):
        b = self.battle
        if b is None:
            return
        a, d = army(v.get("a")), army(v.get("d"))
        if b.get("thrown"):
            slot, key, before = b["thrown"]
            now = a
            if now and now["owner"] and key_of(now) == key and total_men(now) and 2 * total_men(now) < before:
                x = self.armies.get(slot)
                if x and x.captain and not x.captain.maimed:
                    x.captain.maimed = True
                    self.facts.append(("maimed", x.captain.side))
        for x in (a, d):
            if x and x["owner"] and x["slot"] in self.armies and key_of(self.armies[x["slot"]].data) == key_of(x):
                self.armies[x["slot"]].update(x)
        self.commit()

    # ---- what the player chose ----
    def choice(self, n, what, slot, value, a, b):
        x = self.armies.get(slot)
        other = self.armies.get(value) if what == "swap" else None
        if not x or not x.captain or (what == "swap" and not (other and other.captain)):
            self.problems.append("line %d: a choice for an army with no captain here (slot %d)" % (n, slot))
            return
        self.settle(x.captain)
        if what == "background":
            x.captain.background = BACKGROUNDS[value]
        elif what == "trait":
            x.captain.traits.append(TRAITS[value - 1])
            self.facts.append(("trait", x.captain.side, TRAITS[value - 1]))
        elif what == "lead":
            kept, gone = self.dropped.pop(slot, (None, None))
            if kept is None:
                self.problems.append("line %d: a captain chosen for a join that wasn't seen" % n)
                return
            if x.captain.name != value and gone.name == value:
                x.captain = gone
        elif what == "swap":
            self.settle(other.captain)
            x.captain, other.captain = other.captain, x.captain
            x.captain.background = background(a)   # (the new captain, now with the half that stayed)
            other.update(b)
        else:
            raise ValueError("unknown choice " + what)
        x.update(a)
        self.commit()

    # ---- lines ----
    def line(self, n, event, v):
        self.lines[event] += 1
        if event not in ("join.in", "remove", "free", "join.out"):
            self.topup = None
        if event in ("calc.in", "result.in"):
            self.resume(n, v)
        if event not in ("list.begin", "army", "list.end"):
            self.loaded = None
        if event == "start":
            self.close_battle(True)
        elif event == "new.begin":
            self.close_battle(True)
            self.new_root()
            self.starting = True
            self.capon = None
        elif event in ("new.end", "load"):
            self.close_battle(True)
            if event == "new.end":
                if not self.starting:      # its beginning wasn't written: a new campaign all the same
                    self.new_root()
                self.starting = False
            self.options = v.get("opts")
            self.weights = [int(x) for x in v["weights"].split(",")]
            self.rules(v)
        elif event == "list.begin":
            self.list = (v["why"], {})
            self.when_next = (int(v["y"]), int(v["s"]), int(v["turn"]), v["me"])
        elif event == "army":
            a = army(v["a"])
            if self.list is None:
                raise ValueError("an army outside a list")
            self.list[1][a["slot"]] = a
        elif event == "list.end":
            if self.list is None or len(self.list[1]) != int(v["n"]):
                self.problems.append("line %d: an army list that isn't whole" % n)
            if self.list is not None:
                self.end_list(*self.list)
                self.check_captains(n)
            self.list = None
        elif event == "battle.begin":
            self.close_battle(False)
            self.battle = {"line": n, "att": int(v["att"]), "def": int(v["def"]), "cowner": int(v["cowner"]),
                           "weights": [int(x) for x in v["weights"].split(",")], "results": 0}
            self.options = v.get("opts")
            self.rules(v)
        elif event == "calc.in":
            self.callers["calc"][caller(v["from"])] += 1
            c = {"line": n, "from": v["from"], "assault": int(v["assault"]), "castle": int(v["castle"]),
                 "q": int(v["q"]), "chose": int(v["chose"]), "a": army(v["a"]), "d": army(v["d"])}
            if self.battle is None:
                self.problems.append("line %d: auto-calc with no battle begun" % n)
            else:
                self.battle["calc"] = c
        elif event == "calc.out":
            if self.battle and "calc" in self.battle:
                self.check_calc(self.battle, self.battle["calc"], {"a": army(v["a"]), "d": army(v["d"])})
        elif event == "result.in":
            self.result(n, v)
        elif event == "result.out":
            self.result_out(v)
            self.check_captains(n)
        elif event == "raise":
            self.callers["raise"][caller(v["from"])] += 1
            a = army(v.get("a"))
            if a:
                if a["slot"] in self.armies:
                    self.checks["armies gone without a line"] += 1
                    self.end_army(a["slot"], "gone without a line")
                x = self.see(a, raised=True)
                if x and caller(v["from"]) == "a computer lord raising for a garrison":
                    x.reinforcing = a["county"]
                self.commit()
                if caller(v["from"]) == "archers for a finished castle":
                    self.topup = a["slot"]
                self.check_captains(n)
        elif event == "split.in":
            self.see(army(v["a"]), "armies that appeared without a line")
        elif event == "split.out":
            if int(v["ok"]):
                self.see(army(v["a"]))
                self.see(army(v["b"]), raised=True)
                self.commit()
                self.check_captains(n)
            else:
                self.checks["splits that made no army"] += 1
        elif event == "join.in":
            self.see(army(v["a"]), "armies that appeared without a line")
            self.see(army(v["b"]), "armies that appeared without a line")
            self.join = (army(v["a"]), army(v["b"]), v["from"])
        elif event == "join.out":
            if self.join is None:
                self.problems.append("line %d: a join's end without its beginning" % n)
            elif int(v["ok"]):
                a, b, by = self.join
                x, y = self.armies.get(a["slot"]), self.armies.pop(b["slot"], None)
                if x and y:
                    # (the patch's own captains make no such exception: the more experienced stays)
                    if self.topup == b["slot"] and not self.capon:   # joining a garrison at once: its captain stays
                        y.captain = None
                    if not self.capon and y.reinforcing == a["county"] and caller(by) == "an army arriving at a castle":
                        y.captain = None            # a computer lord's reinforcement reaching its garrison: the same
                    if y.captain and (not x.captain or y.captain.xp > x.captain.xp):   # a tie: the army that stays
                        x.captain, y.captain = y.captain, x.captain
                    if y.captain:
                        self.facts.append(("ended", y.captain, "joined to another army"))
                        self.dropped[a["slot"]] = (x.captain, y.captain)
                self.see(army(v["a"]))
                self.commit()
                self.check_captains(n)
            else:
                self.checks["joins refused"] += 1
            self.join = None
        elif event == "remove":
            self.callers["remove"][caller(v["from"])] += 1
            a = army(v["a"])
            if v["in"] != "join" and a and a["owner"]:     # (a join's own removal: join.out)
                self.see(a, "armies that appeared without a line")
                self.end_army(a["slot"], caller(v["from"]))
                self.commit()
        elif event == "free":
            self.callers["free"]["kind %s: %s" % (v["kind"], caller(v["from"]))] += 1
            if v["in"] != "remove" and v["kind"] == "1":
                a = army(v.get("a"))
                if a and a["owner"]:
                    self.see(a, "armies that appeared without a line")
                    self.end_army(a["slot"], caller(v["from"]))
                    self.commit()
        elif event.startswith("cap."):
            self.choice(n, event[4:], int(v["slot"]), int(v["v"]), army(v["a"]), army(v.get("b")))
        else:
            raise ValueError("unknown line " + event)

    def read(self, lines):
        for n, text in enumerate(lines, 1):
            try:
                p = parse(text)
                if p:
                    self.line(n, *p)
            except (ValueError, KeyError, IndexError) as e:
                self.bad.append("line %d: %s" % (n, e))
        self.close_battle(True)
        if self.facts:
            self.commit()
        return self


# ---- the answers ----
def share(n, of):
    return "%d of %d (%.0f%%)" % (n, of, 100.0 * n / of) if of else "0 of 0"


def answers(rec):
    """Everything the report prints, as numbers: {"you": {...}, "computer": {...}, "ratios": Counter}"""
    facts, alive = rec.kept()
    out = {s: {"captains": [], "gone": [], "wins": Counter(), "earned": Counter(), "taken": Counter(), "maimed": 0,
               "no experience": 0, "edge": {e: [0, 0, 0] for e in EDGES}} for s in ("you", "computer")}
    out["ratios"] = Counter()
    out["battles"] = Counter()
    for f in facts:
        if f[0] == "ended":
            out[f[1].side]["captains"].append(f[1])
            out[f[1].side]["gone"].append((f[1], f[2]))
        elif f[0] == "win":
            out[f[1]]["wins"][f[2]] += 1
            out[f[1]]["earned"].update(f[3])
        elif f[0] == "trait":
            out[f[1]]["taken"][f[2]] += 1
        elif f[0] == "maimed":
            out[f[1]]["maimed"] += 1
        elif f[0] == "no experience":
            out[f[1]]["no experience"] += 1
        elif f[0] == "battle":
            out["battles"][(f[1], f[2])] += 1
        elif f[0] == "calc":
            (sa, sd), sides = f[1], f[2]
            ratio = max(sa, sd) * 100 // max(1, min(sa, sd))
            out["ratios"][next((under for under, _ in KEEP if ratio < under), 0)] += 1
            base = autocalc(sa, sd)
            for i, side in enumerate(sides):
                if not side:
                    continue
                for e in EDGES:
                    with_edge = autocalc(sa * (100 + e) // 100, sd) if i == 0 else autocalc(sa, sd * (100 + e) // 100)
                    t = out[side]["edge"][e]
                    t[0] += 1
                    t[1] += with_edge[0] != base[0]
                    t[2] += with_edge[0] == base[0] and with_edge[1] != base[1]
    for c in alive:
        out[c.side]["captains"].append(c)
    return out


def report(rec):
    a = answers(rec)
    p = []
    p.append("Battle record: %d lines, %d battles begun, %d campaigns" % (sum(rec.lines.values()), rec.lines["battle.begin"],
                                                                        len(rec.roots)))
    b = a["battles"]
    p.append("Battles that count (loaded-over ones dropped): yours %d fought, %d calculated; computer against computer %d"
             % (b[("fought", True)], b[("calculated", True)], b[("fought", False)] + b[("calculated", False)]))
    for side, title in (("you", "YOUR ARMIES"), ("computer", "COMPUTER LORDS' ARMIES")):
        s = a[side]
        caps = s["captains"]
        gone = [c for c, _ in s["gone"]]
        p.append("")
        p.append("=== %s: %d captains (%d gone, %d still alive) ===" % (title, len(caps), len(gone), len(caps) - len(gone)))
        p.append("1. How fast would captains climb?")
        w = s["wins"]
        p.append("   wins: %d worth 2, %d worth 1, %d worth 0.5; %d wins without experience (retreat or surrender)"
                 % (w[2], w[1], w[0.5], s["no experience"]))
        for label, group in (("armies that are gone", gone), ("all armies, alive ones so far", caps)):
            c = Counter(x.won() for x in group)
            p.append("   battles won per army, %s: %s" % (label, ", ".join("%d won: %d" % (k, c[k]) for k in sorted(c)) or "none"))
        ends = Counter(why for _, why in s["gone"])
        if ends:
            p.append("   how captains ended: " + "; ".join("%s %d" % (k, v) for k, v in ends.most_common()))
        p.append("2. Are the level totals right?")
        for lv in (2, 4, 6, 8):
            p.append("   level %d reached: %s" % (lv, share(sum(1 for c in caps if level(c.xp) >= lv), len(caps))))
        p.append("3. How often would a bonus matter? (calculated battles with such a captain, the bonus on that side)")
        for e in EDGES:
            n, winner, survivors = s["edge"][e]
            p.append("   %2d%%: winner changes in %s, only the survivors in %s" % (e, share(winner, n), share(survivors, n)))
        p.append("4. Which traits would be common? (wins meeting each condition; taken: the first offered)")
        wins = sum(w.values())
        for t in TRAITS:
            p.append("   %-15s %s, taken %d" % (t, share(s["earned"][t], wins), s["taken"][t]))
        p.append("   Maimed          %d" % s["maimed"])
    p.append("")
    p.append("=== Strength ratios of the calculated battles (stronger / weaker) ===")
    low = 100
    for under, keep in KEEP:
        p.append("   %.1f to under %.1f (winner keeps %d%%): %d" % (low / 100, under / 100, keep, a["ratios"][under]))
        low = under
    p.append("   9.0 and up (winner keeps 100%%): %d" % a["ratios"][0])
    p.append("")
    p.append("=== Checks ===")
    for k in sorted(rec.checks):
        p.append("   %s: %d" % (k, rec.checks[k]))
    for k, v in sorted(rec.loads.items()):
        p.append("   loads %s: %d" % (k, v))
    for what, c in sorted(rec.callers.items()):
        p.append("   %s lines by the code that called:" % what)
        for k, v in c.most_common():
            p.append("      %s: %d" % (k, v))
    for title, found in (("lines that couldn't be read", rec.bad), ("CHECKS FAILED", rec.problems)):
        p.append("   %s: %d" % (title, len(found)))
        for x in found[:40]:
            p.append("      " + x)
        if len(found) > 40:
            p.append("      ... and %d more" % (len(found) - 40))
    return "\n".join(p)


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    with open(argv[1], encoding="ascii", errors="replace") as f:
        rec = Record().read(f.read().splitlines())
    print(report(rec))
    return 1 if rec.problems or rec.bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
