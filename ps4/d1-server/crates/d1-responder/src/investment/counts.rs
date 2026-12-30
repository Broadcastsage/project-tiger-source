// SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
// SPDX-License-Identifier: GPL-2.0-or-later
//! `D1_BOUNTY_COUNTS` (#1228, #1403): what the player does counts on the held bounties and quest steps.
//!
//! The definitions do not say what an objective counts, only its text does: `objective-counts.tsv`
//! lists by hand the ones the server can see. The rest stays at its count.

use std::collections::HashMap;
use std::sync::OnceLock;

use super::husk::Kills;
use crate::tables::{tables, ActivityRow};

/// What a kill was (`kill-kinds.tsv`): the words of each incident its report can list.
fn kinds() -> &'static HashMap<u32, Vec<&'static str>> {
    static K: OnceLock<HashMap<u32, Vec<&'static str>>> = OnceLock::new();
    K.get_or_init(|| {
        crate::tables::rows(include_str!("../../data/social/kill-kinds.tsv"))
            .map(|r| (r[0].parse().expect("kill-kinds.tsv: an incident"), r[1].split(',').collect()))
            .collect()
    })
}

/// Every word of a kill.
pub(super) fn words(of: &[u32]) -> impl Iterator<Item = &'static str> + '_ {
    of.iter().filter_map(|i| kinds().get(i)).flatten().copied()
}

/// Whether a kill was all of `asked` (`fallen+major/ultra`: a Fallen, and a Major or an Ultra).
fn was(of: &[u32], asked: &str) -> bool {
    asked.split('+').all(|any| of.iter().filter_map(|i| kinds().get(i)).flatten().any(|k| any.split('/').any(|a| a == *k)))
}

/// Weapon damage from the equipped instance in the reported slot. Never infer a
/// weapon from the active subclass or from another gun in the loadout.
#[derive(Default, Clone, Copy)]
pub(super) struct Loadout([Option<&'static str>; 3], Option<&'static str>);

fn damage(grid: u32, node: u16, step: u16) -> Option<&'static str> {
    static MAP: OnceLock<HashMap<(u32, u16), &'static str>> = OnceLock::new();
    let steps = MAP.get_or_init(|| include_str!("../rewards/tables/weapon_damage.tsv").lines()
        .filter(|line| !line.starts_with('#') && !line.is_empty())
        .map(|line| {
            let mut fields = line.split_whitespace();
            ((fields.next().unwrap().parse().unwrap(), fields.next().unwrap().parse().unwrap()), fields.next().unwrap())
        }).collect()).get(&(grid, node))?;
    match steps.as_bytes().get(usize::from(step)) {
        Some(b'2') => Some("arc"),
        Some(b'3') => Some("solar"),
        Some(b'4') => Some("void"),
        _ => None,
    }
}

impl Loadout {
    pub(super) fn equipped(s: &super::snapshot::Snapshot) -> Self {
        let mut result = Self::default();
        for id in s.equipped() {
            let Some(item) = s.content_of(id).and_then(super::talents::item_def) else { continue };
            if item.bucket == 3_284_755_031 {
                // The manifest's subclass grids, including both copies of the Taken King subclasses.
                result.1 = match item.talent_grid {
                    875143769 | 4105408709 | 329013260 => Some("solar"),
                    3016402657 | 4027063972 | 1354605290 => Some("arc"),
                    1457455054 | 2164667995 | 3604172206 => Some("void"),
                    _ => None,
                };
                continue;
            }
            let Some(slot) = [1498876634, 2465295065, 953998645].iter().position(|b| *b == item.bucket) else { continue };
            let Some(grid) = crate::rewards::tables::tables().grids.get(&item.talent_grid) else { continue };
            let Some(e) = s.elements.get(&id) else { continue };
            let state = super::talents::grid_state(e, grid);
            result.0[slot] = grid.nodes.iter().zip(state.nodes.iter()).find_map(|(node, value)| {
                if !node.damage || !value.active { return None; }
                damage(grid.hash, node.index, value.step)
            });
        }
        result
    }

    fn matches(self, of: &[u32], source: &str, asked: &str) -> bool {
        let mut filter = asked.split('+');
        let element = filter.next();
        if !filter.all(|word| was(of, word)) { return false; }
        if was(of, "super/grenade") {
            return source != "weapon" && self.1 == element;
        }
        if source == "ability" || was(of, "melee") { return false; }
        let mut slots = ["primary", "special", "heavy"].into_iter().enumerate()
            .filter(|(_, word)| was(of, word));
        let Some((slot, _)) = slots.next() else { return false };
        slots.next().is_none() && self.0[slot] == element
    }
}

pub(super) fn needs_loadout(content: u16) -> bool {
    tables().bounties.get(&content).is_some_and(|b| b.objectives.iter().any(|(o, _)|
        rules().iter().any(|r| r.objective == *o && r.element_filter().is_some())))
}

/// Something the activity host reported of the current player, with the activity it happened in.
#[derive(Debug, Clone, Copy)]
pub enum Event<'a> {
    Kills(&'a [Kills]),
    Patrol,
    Finished,
    /// A raid encounter won, by its id in `activities/definitions/raids.json`.
    Encounter(&'a str),
    /// A Crucible match's outcome word (`crucible:won:place=1:trials=3-1`).
    /// shortcut: a Private Match counts too, until the host's outcome says it was one.
    Match(&'a str),
}

struct Rule {
    objective: u32,
    event: &'static str,
    places: Vec<&'static str>,
}

fn rules() -> &'static [Rule] {
    static R: OnceLock<Vec<Rule>> = OnceLock::new();
    R.get_or_init(|| {
        crate::tables::rows(include_str!("../../data/social/objective-counts.tsv"))
            .map(|r| Rule { objective: r[0].parse().expect("objective-counts.tsv: an objective hash"), event: r[1], places: r[2].split('|').collect() })
            .collect()
    })
}

/// On with `1` (unset, empty or anything else: off).
pub fn on() -> bool {
    std::env::var("D1_BOUNTY_COUNTS").is_ok_and(|v| v.trim() == "1")
}

impl Rule {
    fn element_filter(&self) -> Option<(&str, &str)> {
        self.event.split_once(':').filter(|(source, _)| matches!(*source, "weapon" | "ability" | "damage"))
    }

    /// How much `event`, in one of `at`, adds.
    #[cfg(test)]
    fn adds(&self, event: Event, at: &[&ActivityRow]) -> u32 {
        self.with_loadout(event, at, Loadout::default())
    }

    fn with_loadout(&self, event: Event, at: &[&ActivityRow], gear: Loadout) -> u32 {
        let here = self.places == ["*"] || at.iter().any(|a| {
            self.places.iter().any(|p| *p == a.name || *p == a.type_name || p.parse() == Ok(a.destination) || p.strip_prefix('#').is_some_and(|i| i.parse() == Ok(a.index)))
        });
        if !here {
            return 0;
        }
        match (event, self.event) {
            // An ordinary melee report does not establish that the ability was charged.
            (Event::Kills(k), _) if self.element_filter().is_some() => {
                let (source, filter) = self.element_filter().unwrap();
                k.iter().filter(|kill| gear.matches(&kill.of, source, filter)).fold(0u32, |n, k| n.saturating_add(k.count))
            }
            (Event::Kills(k), rule) if rule == "kill" || rule.starts_with("kill:") => {
                let asked = rule.strip_prefix("kill:");
                k.iter().filter(|k| asked.is_none_or(|a| was(&k.of, a))).fold(0, |n, k| n.saturating_add(k.count))
            }
            (Event::Patrol, "patrol") | (Event::Finished, "finish") => 1,
            (Event::Encounter(id), rule) => (rule.strip_prefix("encounter:") == Some(id)).into(),
            (Event::Match(word), rule) => {
                let mut words = word.split(':').skip(1);
                let won = words.next() == Some("won");
                match rule {
                    "win" => won.into(),
                    "match" => if won { 3 } else { 1 },
                    "trials" => words.any(|w| w.starts_with("trials=")).into(),
                    _ => 0,
                }
            }
            _ => 0,
        }
    }
}

/// What `event` adds to the objectives of `content`, as (objective slot, amount).
pub fn counts(content: u16, event: Event, at: &[&ActivityRow]) -> Vec<(usize, u32)> {
    count_equipped(content, event, at, Loadout::default())
}

pub(super) fn count_equipped(content: u16, event: Event, at: &[&ActivityRow], gear: Loadout) -> Vec<(usize, u32)> {
    let Some(b) = tables().bounties.get(&content) else { return Vec::new() };
    b.objectives.iter().enumerate()
        .map(|(slot, (o, _))| (slot, rules().iter().filter(|r| r.objective == *o).map(|r| r.with_loadout(event, at, gear)).sum()))
        .filter(|c| c.1 > 0)
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn at(name: &str) -> &'static ActivityRow {
        tables().activities.values().find(|a| a.name == name || a.type_name == name).unwrap_or_else(|| panic!("{name}"))
    }

    #[test]
    fn elemental_kills_use_only_the_reported_slot_and_super_counts_once() {
        let weapons = Loadout([Some("solar"), Some("void"), Some("arc")], Some("solar"));
        let credit = |id, of: &[u32]| rules().iter().find(|r| r.objective == id).unwrap()
            .with_loadout(Event::Kills(&[Kills { count: 2, of: of.to_vec() }]), &[], weapons);
        for (id, slot) in [(467655704, 2512), (656253640, 678), (1970485255, 3067)] {
            assert_eq!(credit(id, &[slot]), 2);
            for facts in [&[2512, 678][..], &[993, slot], &[3571, slot], &[]] {
                assert_eq!(credit(id, facts), 0);
            }
        }
        assert_eq!(credit(2890863984, &[993]), 2);
        assert_eq!(credit(2890863984, &[3571]), 2);
        assert_eq!(credit(2890863984, &[1320]), 0);
        assert_eq!(credit(92665560, &[993]), 0);
        assert_eq!(credit(3656967769, &[3067]), 0);
        for id in [45298721, 1977459221] {
            assert_eq!(credit(id, &[993, 1423]), 2);
            assert_eq!(credit(id, &[3571]), 0);
        }
        assert_eq!([0, 1, 2].map(|step| damage(7269682, 4, step)), [Some("void"), Some("solar"), Some("arc")]);
    }

    #[test]
    fn actual_weapon_grid_steps_and_equipment_changes_select_the_damage() {
        use crate::investment::snapshot::{element, tests::{snapshot, with_instance, equip}};
        let mut s = snapshot();
        let sniper = crate::content::item_index(2_203_146_286).unwrap();
        with_instance(&mut s, sniper, 401, vec![0; element::BYTES]);
        equip(&mut s, 7, 401);
        for (state, kind) in [(1, "void"), (2, "solar"), (3, "arc")] {
            s.elements.get_mut(&401).unwrap()[element::NODE_STATES + 5] = state;
            let gear = Loadout::equipped(&s);
            assert!(gear.matches(&[678], "weapon", kind));
            assert!(!gear.matches(&[2512], "weapon", kind));
        }
        equip(&mut s, 7, 0);
        assert!(!Loadout::equipped(&s).matches(&[678], "weapon", "arc"));
    }

    fn items(event: Event, place: &str) -> Vec<u16> {
        let mut v: Vec<u16> = tables().bounties.keys().copied().filter(|c| !counts(*c, event, &[at(place)]).is_empty()).collect();
        v.sort_unstable();
        v
    }

    #[test]
    fn every_listed_objective_is_one_a_bounty_or_quest_step_has_and_every_place_exists() {
        assert!(rules().len() > 40);
        for r in rules() {
            assert!(tables().bounties.values().any(|b| b.objectives.iter().any(|o| o.0 == r.objective)), "{}", r.objective);
            assert_eq!(rules().iter().filter(|o| o.objective == r.objective).count(), 1, "{} is listed twice", r.objective);
            assert!(["kill", "patrol", "finish", "win", "match", "trials"].contains(&r.event) || r.event.starts_with("encounter:")
                || matches!(r.event, "ability:solar" | "ability:void" | "ability:arc" | "weapon:arc" | "weapon:solar" | "weapon:void" | "damage:arc+fallen")
                || r.event.strip_prefix("kill:").is_some_and(|k| k.split(['+', '/']).all(|w| kinds().values().flatten().any(|x| *x == w))), "{}", r.event);
            for p in r.places.iter().filter(|p| **p != "*") {
                assert!(tables().activities.values().any(|a| a.name == *p || a.type_name == *p || p.parse() == Ok(a.destination) || *p == format!("#{}", a.index)), "{p}");
            }
        }
    }

    #[test]
    fn a_match_counts_by_its_result_and_its_playlist() {
        // Live Fire Exercise (three versions), Making an Impact, Trial Run.
        let any = [7473, 7571, 7592, 7799];
        let won = items(Event::Match("crucible:won:place=1"), "Clash");
        assert!(any.iter().all(|c| won.contains(c)) && !won.contains(&7493), "{won:?}");
        assert!(won.len() > any.len(), "the Clash bounties count too");
        assert_ne!(won, items(Event::Match("crucible:won:place=1"), "Control"));
        assert!(items(Event::Match("crucible:lost:place=2:trials=2-3"), "Clash").contains(&7493));
        assert!(!items(Event::Match("crucible:lost:mercy:place=6"), "Clash").iter().any(|c| any.contains(c)));
    }

    #[test]
    fn kills_and_patrols_count_where_they_were_made() {
        let three = [Kills { count: 3, of: vec![] }];
        let (mars, moon) = (items(Event::Kills(&three), "Blood in the Garden"), items(Event::Kills(&three), "Patrol the Moon"));
        assert!(!mars.is_empty() && !moon.is_empty() && !mars.iter().any(|c| moon.contains(c)), "{mars:?} {moon:?}");
        assert_eq!(counts(mars[0], Event::Kills(&three), &[at("Blood in the Garden")]), [(0, 3)]);
        assert!(!items(Event::Patrol, "Patrol the Moon").is_empty());
        assert!(counts(mars[0], Event::Kills(&three), &[]).is_empty(), "nowhere known: not counted");
    }

    #[test]
    fn a_race_counts_on_what_asks_for_it_and_only_where_it_asks() {
        let of = |race| [Kills { count: 2, of: vec![734, race] }, Kills { count: 1, of: vec![734] }];
        let (hive, fallen) = (of(2414), of(3856));
        let adds = |k: &[Kills], place: &str, objective: u32| rules().iter().find(|r| r.objective == objective).unwrap().adds(Event::Kills(k), &[at(place)]);
        // Hive Hunting, Eliksni Hunting, Thin the Pack (the Moon).
        assert_eq!([adds(&hive, "Patrol the Moon", 3_187_300_247), adds(&fallen, "Patrol the Moon", 3_187_300_247)], [2, 0]);
        assert_eq!([adds(&fallen, "Blood in the Garden", 3_328_171_211), adds(&hive, "Blood in the Garden", 3_328_171_211)], [2, 0]);
        assert_eq!([adds(&fallen, "Patrol the Moon", 3_240_413_255), adds(&fallen, "Blood in the Garden", 3_240_413_255)], [2, 0]);
    }

    /// Kill reports of hosted sessions, each as the client sent it.
    #[test]
    fn a_kill_counts_on_what_it_was_made_with_and_for_the_enemys_rank() {
        let adds = |of: &[u32], place: &str, objective: u32| {
            rules().iter().find(|r| r.objective == objective).unwrap().adds(Event::Kills(&[Kills { count: 1, of: of.to_vec() }]), &[at(place)])
        };
        // A Fallen Major, and a Dreg.
        let (major, dreg) = ([2389, 2793, 3856, 1846, 2920, 1864, 3072, 3336, 604, 970, 2601, 812], [2389, 3246, 3856, 1220, 1864, 3336, 3020, 812]);
        // House Breaking, Most Wanted, Elite Breaker (Cabal).
        assert_eq!([1_084_151_387, 3_727_708_725, 1_900_152_550].map(|o| adds(&major, "Patrol the Moon", o)), [1, 1, 0]);
        assert_eq!([1_084_151_387, 3_727_708_725, 1_900_152_550].map(|o| adds(&dreg, "Patrol the Moon", o)), [0, 0, 0]);
        // Quick Drops, Primary Precision, Exploding Light, Slay Enemies (grenade or melee).
        let of = |of: &[u32]| [4_167_680_434, 221_270_182, 2_593_822_557, 2_675_483_026].map(|o| adds(of, "Patrol the Moon", o));
        assert_eq!([of(&[2389, 2512, 3868]), of(&[2389, 2512]), of(&[2389, 3571]), of(&[2389, 1320])], [[1, 1, 0, 0], [0; 4], [0, 0, 1, 1], [0, 0, 0, 1]]);
        // Dreadnaught Pugilist: Taken, by melee, on the Dreadnaught.
        assert_eq!([adds(&[3227, 1320], "Patrol the Dreadnaught", 2_973_183_388), adds(&[3227, 1320], "Patrol the Moon", 2_973_183_388), adds(&[2414, 1320], "Patrol the Dreadnaught", 2_973_183_388)], [1, 0, 0]);
    }
}
