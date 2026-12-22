// SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
// SPDX-License-Identifier: GPL-2.0-or-later

import assert from "node:assert/strict";
import { describe, it } from "node:test";
import { findBullshcript, loadBullshcript } from "../src/bullshcript.mjs";
import { IncidentTable } from "../src/incidents.mjs";
import { ScriptSet } from "../src/scripts.mjs";
import { ActivitySession } from "../src/session.mjs";
import { SYNTHETIC_FILES } from "./synthetic.mjs";

const skip = findBullshcript() ? false : "no built BullShcript checkout (set D1_BULLSHCRIPT_DIR)";

async function start(players) {
  const bs = await loadBullshcript();
  const s = await ActivitySession.create({
    activity: "test_cine", bs, emit: () => undefined, incidents: new IncidentTable(), phaseIndex: 1, scripts: new ScriptSet(bs.api, SYNTHETIC_FILES),
  });
  s.handle({ type: "start" });
  if (players) s.handle({ players: players.map((key, slot) => ({ key, ready: true, slot })), type: "players" });
  s.handle({ key: "1", type: "player_spawned" });
  const said = [];
  const tick = () => { for (const m of s.handle({ now: s.ticks + 1, type: "tick" })) if (m.type === "all_dead") said.push(m.dead); };
  tick();
  return { s, said, step: (m) => { for (const x of s.handle(m) ?? []) if (x.type === "all_dead") said.push(x.dead); tick(); } };
}

describe("who is dead", { skip }, () => {
  it("counts a player who spawned again as alive, and sees the next death", async () => {
    const { said, step } = await start();
    step({ key: "1", type: "player_died" });
    step({ key: "1", type: "player_spawned" });
    step({ key: "1", type: "player_died" });
    assert.deepEqual(said, [true, false, true]);
  });

  it("is all of them only when nobody is left standing", async () => {
    const { said, step } = await start(["1", "2"]);
    step({ key: "1", type: "player_died" });
    step({ key: "1", type: "player_spawned" });
    step({ key: "2", type: "player_died" });
    assert.deepEqual(said, []);
    step({ key: "1", type: "player_died" });
    assert.deepEqual(said, [true]);
  });
});
