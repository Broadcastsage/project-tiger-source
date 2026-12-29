// SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
// SPDX-License-Identifier: GPL-2.0-or-later
// King of the Mountain (mission_pug), offline: Sepiks stands over the temple, leaves it for the arena, and dies once, there.

import assert from "node:assert/strict";
import { dirname, join, resolve } from "node:path";
import { describe, it } from "node:test";
import { fileURLToPath } from "node:url";
import { findBullshcript, loadBullshcript } from "../src/bullshcript.mjs";
import { IncidentTable } from "../src/incidents.mjs";
import { ScriptSet, synthesiseLifetimeBinders } from "../src/scripts.mjs";
import { ActivitySession, bundlesPathFor, readBundlesFile } from "../src/session.mjs";

const SCRIPTS = resolve(dirname(fileURLToPath(import.meta.url)), "../../../ps4/scripts/56578");
const WORLD = "mission_pug";
const TOP = 4;
const BOSS = 5;
const content = bundlesPathFor(WORLD, process.env);
const skip = !findBullshcript() ? "no built BullShcript checkout" : !content ? "no content export (set D1_BUNDLES_DIR)" : false;
if (skip) console.log(`# Sepiks's fight skipped: ${skip}`);

describe("King of the Mountain: Sepiks (replay, assist off)", { skip }, () => {
  const open = async (phase) => {
    const bs = await loadBullshcript();
    const bundles = readBundlesFile(content);
    const { scripts } = synthesiseLifetimeBinders(ScriptSet.fromDir(bs.api, join(SCRIPTS, WORLD)), bundles);
    const session = await ActivitySession.create({ activity: WORLD, bs, bundles, emit: () => undefined, incidents: IncidentTable.load(), phaseIndex: phase, scripts });
    const rows = bundles.bundles.flatMap((b) => b.rows.map((r) => ({ ...r, bundle: b.bundle >>> 0 })));
    const squads = rows.filter((r) => r.typeId === 1);
    const bodies = new Map();
    const logs = [];
    const take = (out) => {
      for (const m of out) {
        if (m.type === "log") logs.push(m.text);
        for (const c of m.type === "rows" ? m.changes : []) {
          const row = c.kind === "squad" && squads.find((r) => r.bundle === c.item.bundle >>> 0 && r.typeIndex === c.item.typeIndex);
          if (row) bodies.set(row.name, c.state.bodies ?? 0);
        }
      }
    };
    const of = (name) => rows.find((r) => r.name === name || r.name.endsWith(`.${name}`));
    const tell = (type, name, more) => take(session.handle({ type, bundle: of(name).bundle, type_index: of(name).typeIndex, ...more }));
    const wait = (seconds) => { for (let i = 0; i < seconds * session.tickHz; i++) take(session.handle({ now: session.ticks + 1, type: "tick" })); };
    const bodiesOf = (n) => bodies.get(of(n).name) ?? 0;
    const stand = (n) => tell("squad_alive", n, { count: bodiesOf(n) });
    const kill = (n) => {
      stand(n);
      wait(1);
      tell("squad_tally", n, { tally: [bodiesOf(n)] });
      tell("squad_alive", n, { count: 0 });
      wait(1);
    };
    // Everybody placed but those named dies, whoever comes after them too.
    const clear = (...but) => {
      for (let i = 0; i < 12; i++) {
        for (const [n, count] of [...bodies]) if (count > 0 && !but.some((b) => of(b).name === n)) { kill(n); bodies.set(n, 0); }
        wait(5);
      }
    };
    take(session.handle({ type: "start" }));
    take(session.handle({ key: "0", type: "player_spawned" }));
    wait(20);
    return { bodiesOf, clear, kill, logs, stand, tell, wait };
  };
  const said = (s, objective, what) => s.logs.some((l) => l.includes(`${objective}._player_objective`) && l.endsWith(`player objective ${what}`));
  const atTemple = async () => {
    const s = await open(TOP);
    s.clear();
    s.tell("trigger", "obj_sepiks_investigate._player_trigger", { key: "0" });
    s.wait(5);
    assert.ok(said(s, "obj_kill_worshippers", "active"), "the Fallen are to be killed");
    return s;
  };

  it("he is over the temple while its Fallen fight, and gone at half his health", async () => {
    const s = await atTemple();
    assert.ok(s.bodiesOf("sq_sepiks") > 0, "there with them");
    s.stand("sq_sepiks");
    s.tell("actor_health", "sq_sepiks__sepiks", { fraction: 0.6 });
    s.wait(10);
    assert.ok(s.bodiesOf("sq_sepiks") > 0, "not yet");
    s.tell("actor_health", "sq_sepiks__sepiks", { fraction: 0.45 });
    s.wait(10);
    assert.equal(s.bodiesOf("sq_sepiks"), 0, "he has left");
    assert.ok(!said(s, "obj_kill_worshippers", "complete"), "his Fallen are still to be killed");
  });

  it("the Fallen's death alone moves the mission on, and it does not wait for him to be killed there", async () => {
    const s = await atTemple();
    s.stand("sq_sepiks");
    s.clear("sq_sepiks");
    s.wait(10);
    assert.equal(s.bodiesOf("sq_sepiks"), 0, "he has left");
    assert.ok(said(s, "obj_kill_worshippers", "complete"));
    s.tell("trigger", "pt_top_070_10", { key: "0" });
    s.wait(10);
    assert.ok(said(s, "obj_sepiks_kill", "complete"), "the party is on its way to the arena");
  });

  it("in the arena he stands from the start, his Fallen come as he is hurt, and his death ends the fight", async () => {
    const s = await open(BOSS);
    assert.ok(s.bodiesOf("sq_sepiks_final") > 0, "there from the start");
    s.stand("sq_sepiks_final");
    s.wait(5);
    assert.equal(s.bodiesOf("sq_boss_reinforce_1"), 0);
    s.tell("actor_health", "sq_sepiks_final__sepiks", { fraction: 0.55 });
    s.wait(5);
    assert.ok(s.bodiesOf("sq_boss_reinforce_1") > 0 && s.bodiesOf("sq_boss_reinforce_2") > 0, "two calls answered");
    assert.equal(s.bodiesOf("sq_boss_reinforce_3"), 0, "not the third");
    s.stand("sq_boss_reinforce_1");
    s.tell("actor_health", "sq_sepiks_final__sepiks", { fraction: 0 });
    s.kill("sq_sepiks_final");
    s.wait(15);
    assert.ok(said(s, "obj_kill_sepiks", "complete"), "done, whoever else still stands");
  });
});
