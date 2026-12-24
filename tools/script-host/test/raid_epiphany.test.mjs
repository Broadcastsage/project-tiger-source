// SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The project's own King's Fall scripts (ps4/scripts/56578/raid_epiphany): they
// compile on their own, and, against the private content export, a made-up client
// and party (raid_client.mjs, raid_epiphany_parties.mjs) play them from the Hall
// of Souls to activity_complete, wipes included. The compile test needs only
// BullShcript; the replay skips without D1_BUNDLES_DIR (the content export),
// saying so.
//
// Offline: no emulator, no client, no player. Nothing here says the raid works
// in game.

import assert from "node:assert/strict";
import { existsSync, readdirSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { describe, it } from "node:test";
import { fileURLToPath } from "node:url";
import { findBullshcript, loadBullshcript } from "../src/bullshcript.mjs";
import { IncidentTable } from "../src/incidents.mjs";
import { ScriptSet, scriptsDirFromEnv, synthesiseLifetimeBinders } from "../src/scripts.mjs";
import { ActivitySession, bundlesPathFor, readBundlesFile } from "../src/session.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const FOLDER = resolve(HERE, "../../../ps4/scripts/56578/raid_epiphany");

// The phase rows in the order the raid plays them, and the mission file each is.
const PHASES = [
  "ring_of_blood_phase",
  "platforming_phase",
  "control_phase",
  "knight_boss_phase",
  "chamber_phase",
  "ogre_boss_phase",
  "traps_phase",
  "scepter_phase",
  "oryx_boss_phase",
];
// The slice set each of them begins in: the host makes only its bundles active.
const AREAS = [72, 16, 64, 64, 32, 32, 144, 120, 120];

const LIMIT_SECONDS = 3600; // of script time (ours; the whole raid takes the made-up party some 2400)
const SIX = ["a", "b", "c", "d", "e", "f"];

const skipCompile = findBullshcript() ? false : "no built BullShcript checkout (set D1_BULLSHCRIPT_DIR)";
const bundlesFile = bundlesPathFor("raid_epiphany");
const skipReplay = skipCompile || (bundlesFile ? false : "D1_BUNDLES_DIR is not set to the content export folder holding raid_epiphany.json");
if (skipReplay) {
  console.log(`# raid_epiphany replay skipped: ${skipReplay}`);
}

function sourceFiles(dir) {
  const out = [];
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const path = join(dir, entry.name);
    if (entry.isDirectory()) out.push(...sourceFiles(path));
    else if (/\.(es|esp|esu|bs)$/.test(entry.name)) out.push(path);
  }
  return out;
}

describe("the King's Fall script folder", () => {
  it("carries the licence header in every script", () => {
    const files = sourceFiles(FOLDER);
    assert.ok(files.length > 20, "the folder has its scripts");
    for (const path of files) {
      const head = readFileSync(path, "utf8").split("\n", 2);
      assert.match(head[0], /^# SPDX-FileCopyrightText: /, path);
      assert.equal(head[1], "# SPDX-License-Identifier: GPL-2.0-or-later", path);
    }
  });

  it("is what D1_SCRIPTS_DIR_FOR=raid_epiphany=<folder> names", () => {
    assert.equal(scriptsDirFromEnv({ D1_SCRIPTS_DIR_FOR: `raid_epiphany=${FOLDER}` }, "raid_epiphany"), FOLDER);
    assert.ok(existsSync(join(FOLDER, "es/raid_epiphany/raid_epiphany.es")));
  });

  it("compiles with no errors and starts activity raid_epiphany with nine phases in order", { skip: skipCompile }, async () => {
    const bs = await loadBullshcript();
    const scripts = ScriptSet.fromDir(bs.api, FOLDER);
    const activity = scripts.activity("raid_epiphany");
    assert.ok(activity, "a script starts raid_epiphany");
    assert.deepEqual(activity.phases.map((p) => p.name), PHASES);
    assert.equal(activity.missions.length, 9);
    const errors = [...scripts.errorsByPath].flatMap(([path, list]) => list.map((e) => `${path}:${e}`));
    assert.deepEqual(errors, []);
  });
});

describe("the King's Fall replay on the content export", { skip: skipReplay }, () => {
  it("binds to the content's rows, and only the world's group needs a binder", async () => {
    const bs = await loadBullshcript();
    const bundles = readBundlesFile(bundlesFile);
    const { notes, scripts } = synthesiseLifetimeBinders(ScriptSet.fromDir(bs.api, FOLDER), bundles);
    assert.equal(notes.length, 1, notes.join("; "));
    const session = await ActivitySession.create({ activity: "raid_epiphany", bs, bundles, emit: () => undefined, incidents: IncidentTable.load(), phaseIndex: 0, scripts });
    const loaded = session.loaded();
    assert.equal(loaded.stand_in, false, "on the content's own rows");
    assert.deepEqual(loaded.compile_errors, []);
    const messages = [...session.handle({ type: "start" }), ...session.handle({ key: "0", type: "player_spawned" })];
    // The first statue has two Relics, the others four: the clocks of the two it has not are nobody's.
    assert.deepEqual(messages.find((m) => m.type === "ready").unresolved, [2, 3].map((n) => `epiphany_statue_lock[0]._clock[${n}]`), "every member binds to a row of the content");
  });

  const play = async (from, party, until, { seed = 1, limit = LIMIT_SECONDS } = {}) => {
    const { World } = await import("./raid_client.mjs");
    const w = new World({ activity: "raid_epiphany", file: bundlesFile, players: SIX, seed });
    await w.start(PHASES.indexOf(from), AREAS[PHASES.indexOf(from)]);
    await w.run(limit, party, (world) => until(world) || world.errors.length > 0 || world.wiped > 3);
    assert.deepEqual(w.errors, [], `no script thread failed (phase ${w.phase}, at ${w.now / 10} s)`);
    return w;
  };
  const next = (phase) => (w) => w.phase === PHASES[PHASES.indexOf(phase) + 1];

  it("is played from the Hall of Souls to its end by a made-up party of six", async () => {
    const P = await import("./raid_epiphany_parties.mjs");
    const stats = Object.fromEntries(["hall", "ships", "totems", "warpriest", "maze", "golgoroth", "transept", "daughters", "oryx"].map((k) => [k, {}]));
    const parts = Object.entries(stats).map(([k, own]) => P[k]({ stats: own })), phases = [];
    const w = await play(PHASES[0], (world) => {
      if (world.phase !== phases.at(-1)) phases.push(world.phase);
      for (const part of parts) part(world);
    }, (world) => world.complete);
    assert.ok(w.complete, `activity_complete (phase ${w.phase}, at ${w.now / 10} s)`);
    assert.deepEqual([phases, w.wiped], [PHASES, 0], "the nine phases, once each, in order, and nobody wiped");
    assert.deepEqual([stats.hall.lost, stats.hall.order.length], [0, 6], "six statues");
    assert.deepEqual([stats.warpriest.broken, stats.oryx.bursts, stats.oryx.rains], [0, 16, 1], "sixteen Corrupted Lights, and one rain of bombs");
    assert.deepEqual(stats.oryx.rounds.map((r, i, all) => i > 0 && r === all[i - 1]).filter(Boolean), [], "his fist comes down on another plate every round");
  });

  // What goes wrong for a party, and what the raid makes of it.
  for (const [name, part, phase, options, check] of [
    ["the Daughters' song without an aura ends the attempt", "daughters", "scepter_phase", { late: 1 }, (w, s) => assert.deepEqual([w.wiped, s.why], [1, ["the song"]])],
    ["a plate left at the Daughters makes the platforms fade, and they come again", "daughters", "scepter_phase", { off: 1 }, (w) => assert.equal(w.wiped, 0)],
    ["who falls on his way up to the Relic is followed by another", "daughters", "scepter_phase", { fall: 1 }, (w, s) => assert.ok(new Set(s.torn).size >= 2, String(s.torn))],
    ["Oryx' chest not hurt enough ends the attempt", "oryx", "oryx_boss_phase", { weak: 1 }, (w, s) => assert.deepEqual([w.wiped, s.why], [1, ["the Darkness"]])],
    ["Oryx regains the favor of the Darkness when no light bursts on him", "oryx", "oryx_boss_phase", { dark: 1 }, (w, s) => assert.deepEqual([w.wiped, s.bursts >= 16, s.rounds.length >= 5], [0, true, true])],
    ["a client that names nobody: the aura goes to who took the Relic", "oryx", "oryx_boss_phase", { nameless: 1 }, (w, s) => assert.deepEqual([w.wiped, s.stolen >= 4], [0, true])],
  ]) {
    it(name, async () => {
      const P = await import("./raid_epiphany_parties.mjs");
      const stats = {};
      const w = await play(phase, P[part]({ ...options, stats }), phase === PHASES.at(-1) ? (world) => world.complete : next(phase), { limit: 1500 });
      assert.ok(w.complete || w.phase !== phase, `${part} goes on (at ${w.now / 10} s): ${JSON.stringify(stats)}`);
      check(w, stats);
    });
  }
});

describe("a per-activity folder with shared files from the main folder", { skip: skipCompile }, () => {
  it("takes the shared binders it lacks, lets its own win, and logs where each came from", async () => {
    const { mkdtempSync, mkdirSync, rmSync, writeFileSync } = await import("node:fs");
    const { tmpdir } = await import("node:os");
    const bs = await loadBullshcript();
    const root = mkdtempSync(join(tmpdir(), "d1-shared-"));
    try {
      const put = (dir, path, text) => {
        mkdirSync(dirname(join(root, dir, path)), { recursive: true });
        writeFileSync(join(root, dir, path), text);
      };
      const binder = (name, extra) =>
        `@activity_bundle("${name}")\nclass c_encounter__${name} : c_encounter:\n    int ${extra}\n`;
      put("main", "bs/activities/common/a_common.bs", binder("a_common", "from_main"));
      put("main", "bs/activities/common/b_common.bs", binder("b_common", "from_main"));
      put("main", "es/world/not_shared.es", "int x\n");
      put("own", "bs/activities/common/b_common.bs", binder("b_common", "from_own"));
      const lines = [];
      const set = ScriptSet.fromDirWithShared(bs.api, join(root, "own"), join(root, "main"), (t) => lines.push(t));
      assert.deepEqual([...set.byPath.keys()].sort(), ["bs/activities/common/a_common.bs", "bs/activities/common/b_common.bs"]);
      assert.match(set.byPath.get("bs/activities/common/b_common.bs").text, /from_own/, "the activity's folder wins");
      assert.match(set.byPath.get("bs/activities/common/a_common.bs").text, /from_main/);
      assert.ok(lines.some((l) => l.includes("a_common.bs") && l.includes("main script folder")));
      assert.ok(lines.some((l) => l.includes("b_common.bs") && l.includes("activity's folder")));
    } finally {
      rmSync(root, { force: true, recursive: true });
    }
  });
});
