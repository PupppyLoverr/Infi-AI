//! `org.cupertino.Displays1` for Cupertino Settings' Displays pane, on top of the compositor's own
//! `org.cutefish.DisplayConfig1` (GetState / SetConfiguration). Positions become the compositor's
//! edge placements; scale, refresh rate and position changes are applied at once (no preview).
use zbus::blocking::Connection;
use zbus::fdo::{Error, Result};
use zbus::interface;

const NAME: &str = "org.cutefish.DisplayConfig";
const PATH: &str = "/org/cutefish/DisplayConfig1";
const IFACE: &str = "org.cutefish.DisplayConfig1";

/// width, height, refreshMilliHz, pixelClockKHz, horizontalTotal, verticalTotal, flags, preferred, current, name
pub type Mode = (i32, i32, i32, i32, i32, i32, u32, bool, bool, String);
/// The same without `current`, as a request carries it.
pub type RequestedMode = (i32, i32, i32, i32, i32, i32, u32, bool, String);
/// sessionId, persistentKey, portKey, edidKey, connectorName, devicePath, baseConnectorKey, pathTopology,
/// make, model, physicalWidthMm, physicalHeightMm, connectionType, capabilities, recommendedScale120, modes
pub type Physical = (String, String, String, String, String, String, String, Vec<String>, String, String, i32, i32, u32, u32, u32, Vec<Mode>);
/// id, waylandName, destinations, x, y, width, height, workX, workY, workWidth, workHeight, scale120, rotation, primary
pub type Logical = (String, String, Vec<String>, i32, i32, i32, i32, i32, i32, i32, i32, u32, u32, bool);
/// displayId, parentId, edge (0 top, 1 right, 2 bottom, 3 left), offset
pub type Placement = (String, String, u32, i32);
pub type State = (String, String, u64, u64, Vec<Physical>, Vec<Logical>, Vec<Placement>, String, u64);
/// What Cupertino's `ListDisplays` gives per display (see cupertino-settings services.rs DisplayRecord).
pub type Record = (String, String, bool, i32, i32, i32, i32, u32, f64, String, Vec<(i32, i32, u32)>, (u32, u32));
pub type Request = (String, bool, RequestedMode, u32, u32);

fn transform(rotation: u32) -> String {
    match rotation % 360 {
        90 => "90",
        180 => "180",
        270 => "270",
        _ => "normal",
    }
    .into()
}

fn current(p: &Physical) -> Option<&Mode> {
    p.15.iter().find(|m| m.8).or_else(|| p.15.iter().find(|m| m.7)).or_else(|| p.15.first())
}

/// The compositor's state as Cupertino's records: one per physical display, placed where its logical
/// display is; a display no logical display shows is off.
pub fn records(state: &State) -> Vec<Record> {
    state
        .4
        .iter()
        .map(|p| {
            let logical = state.5.iter().find(|l| l.2.contains(&p.0));
            let mode = current(p);
            let mut modes: Vec<(i32, i32, u32)> = p.15.iter().map(|m| (m.0, m.1, m.2.max(0) as u32)).collect();
            modes.dedup();
            let description = format!("{} {}", p.8, p.9).trim().to_string();
            (
                p.4.clone(),
                if description.is_empty() { p.4.clone() } else { description },
                logical.is_some() && mode.is_some(),
                logical.map(|l| l.3).unwrap_or(0),
                logical.map(|l| l.4).unwrap_or(0),
                mode.map(|m| m.0).unwrap_or(0),
                mode.map(|m| m.1).unwrap_or(0),
                mode.map(|m| m.2.max(0) as u32).unwrap_or(0),
                logical.map(|l| f64::from(l.11) / 120.0).unwrap_or(1.0),
                transform(logical.map(|l| l.12).unwrap_or(0)),
                modes,
                (p.10.max(0) as u32, p.11.max(0) as u32),
            )
        })
        .collect()
}

fn requested(m: &Mode) -> RequestedMode {
    (m.0, m.1, m.2, m.3, m.4, m.5, m.6, m.7, m.9.clone())
}

/// The configuration that keeps everything as it is: one request per shown physical display.
pub fn unchanged(state: &State) -> (Vec<Request>, String) {
    let mut requests = Vec::new();
    let mut primary = String::new();
    for l in &state.5 {
        for id in &l.2 {
            if let Some(p) = state.4.iter().find(|p| &p.0 == id) {
                if let Some(m) = current(p) {
                    requests.push((p.0.clone(), true, requested(m), l.11, l.12));
                }
            }
            if l.13 && primary.is_empty() {
                primary = id.clone();
            }
        }
    }
    if primary.is_empty() {
        primary = requests.first().map(|r| r.0.clone()).unwrap_or_default();
    }
    (requests, primary)
}

/// Where `moved` sits against `parent` once its top-left corner is at (x, y): the edge it touches and the
/// offset along it.
pub fn placement(moved: &str, parent: &Logical, x: i32, y: i32, width: i32, _height: i32) -> Placement {
    let (px, py, pw, ph) = (parent.3, parent.4, parent.5, parent.6);
    let (edge, offset) = if x >= px + pw {
        (1, y - py)
    } else if x + width <= px {
        (3, y - py)
    } else if y >= py + ph {
        (2, x - px)
    } else {
        (0, x - px)
    };
    (moved.to_string(), parent.0.clone(), edge, offset)
}

pub struct Displays;

impl Displays {
    fn state(bus: &Connection) -> Result<State> {
        let reply = bus.call_method(Some(NAME), PATH, Some(IFACE), "GetState", &()).map_err(|e| Error::Failed(format!("display server: {e}")))?;
        reply.body().deserialize::<State>().map_err(|e| Error::Failed(format!("display state: {e}")))
    }

    fn set(bus: &Connection, state: &State, requests: Vec<Request>, primary: String, placements: Vec<Placement>) -> Result<()> {
        let mirrors: Vec<Vec<String>> = state.5.iter().filter(|l| l.2.len() > 1).map(|l| l.2.clone()).collect();
        bus.call_method(Some(NAME), PATH, Some(IFACE), "SetConfiguration", &(state.0.as_str(), state.2, state.3, requests, primary, placements, mirrors))
            .map(drop)
            .map_err(|e| Error::Failed(format!("not applied: {e}")))
    }

    fn physical<'a>(state: &'a State, connector: &str) -> Result<&'a Physical> {
        state.4.iter().find(|p| p.4 == connector).ok_or_else(|| Error::InvalidArgs(format!("no display {connector}")))
    }
}

fn bus() -> Result<Connection> {
    Connection::session().map_err(|e| Error::Failed(e.to_string()))
}

#[interface(name = "org.cupertino.Displays1")]
impl Displays {
    fn list_displays(&self) -> Result<Vec<Record>> {
        Ok(records(&Self::state(&bus()?)?))
    }

    fn set_scale(&self, connector: &str, scale: f64) -> Result<()> {
        if !(0.5..=4.0).contains(&scale) {
            return Err(Error::InvalidArgs("scale out of range".into()));
        }
        let bus = bus()?;
        let state = Self::state(&bus)?;
        let id = Self::physical(&state, connector)?.0.clone();
        let (mut requests, primary) = unchanged(&state);
        for r in requests.iter_mut().filter(|r| r.0 == id) {
            r.3 = (scale * 120.0).round() as u32;
        }
        Self::set(&bus, &state, requests, primary, state.6.clone())
    }

    fn set_refresh_rate(&self, connector: &str, mhz: u32) -> Result<()> {
        let bus = bus()?;
        let state = Self::state(&bus)?;
        let p = Self::physical(&state, connector)?;
        let now = current(p).ok_or_else(|| Error::Failed("no current mode".into()))?;
        let best = p
            .15
            .iter()
            .filter(|m| m.0 == now.0 && m.1 == now.1)
            .min_by_key(|m| (i64::from(m.2) - i64::from(mhz)).abs())
            .ok_or_else(|| Error::Failed("no mode".into()))?;
        let (mut requests, primary) = unchanged(&state);
        for r in requests.iter_mut().filter(|r| r.0 == p.0) {
            r.2 = requested(best);
        }
        Self::set(&bus, &state, requests, primary, state.6.clone())
    }

    fn set_position(&self, connector: &str, x: i32, y: i32) -> Result<()> {
        let bus = bus()?;
        let state = Self::state(&bus)?;
        let id = Self::physical(&state, connector)?.0.clone();
        let mine = state.5.iter().find(|l| l.2.contains(&id)).ok_or_else(|| Error::Failed("display is off".into()))?;
        let parent = state
            .5
            .iter()
            .filter(|l| l.0 != mine.0)
            .max_by_key(|l| l.13)
            .ok_or_else(|| Error::Failed("only one display: nothing to place it against".into()))?;
        let mut placements: Vec<Placement> = state.6.iter().filter(|p| p.0 != mine.0 && !(p.0 == parent.0 && p.1 == mine.0)).cloned().collect();
        placements.push(placement(&mine.0, parent, x, y, mine.5, mine.6));
        let (requests, primary) = unchanged(&state);
        Self::set(&bus, &state, requests, primary, placements)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn mode(w: i32, h: i32, r: i32, current: bool) -> Mode {
        (w, h, r, 0, 0, 0, 0, current, current, format!("{w}x{h}"))
    }

    fn state() -> State {
        let p1: Physical = ("d1".into(), "".into(), "".into(), "".into(), "Virtual-1".into(), "".into(), "".into(), vec![], "QEMU".into(), "Monitor".into(), 520, 290, 0, 0, 120, vec![mode(1920, 1080, 60000, true), mode(1920, 1080, 75000, false), mode(1280, 720, 60000, false)]);
        let p2: Physical = ("d2".into(), "".into(), "".into(), "".into(), "Virtual-2".into(), "".into(), "".into(), vec![], "".into(), "".into(), 0, 0, 0, 0, 120, vec![mode(1280, 800, 60000, true)]);
        let l1: Logical = ("l1".into(), "Virtual-1".into(), vec!["d1".into()], 0, 0, 1920, 1080, 0, 0, 1920, 1080, 120, 0, true);
        let l2: Logical = ("l2".into(), "Virtual-2".into(), vec!["d2".into()], 1920, 0, 1280, 800, 1920, 0, 1280, 800, 240, 90, false);
        ("inst".into(), "seat0".into(), 3, 7, vec![p1, p2], vec![l1, l2], vec![("l2".into(), "l1".into(), 1, 0)], "".into(), 0)
    }

    #[test]
    fn records_carry_position_mode_scale_and_rotation() {
        let r = records(&state());
        assert_eq!(r.len(), 2);
        assert_eq!((r[0].0.as_str(), r[0].1.as_str(), r[0].2, r[0].5, r[0].6, r[0].7), ("Virtual-1", "QEMU Monitor", true, 1920, 1080, 60000));
        assert_eq!(r[0].11, (520, 290));
        assert_eq!((r[1].3, r[1].8, r[1].9.as_str(), r[1].1.as_str()), (1920, 2.0, "90", "Virtual-2"));
    }

    #[test]
    fn unchanged_keeps_every_display_and_the_primary() {
        let (requests, primary) = unchanged(&state());
        assert_eq!(primary, "d1");
        assert_eq!(requests.len(), 2);
        assert_eq!((requests[1].3, requests[1].4), (240, 90));
    }

    #[test]
    fn positions_become_edge_placements() {
        let s = state();
        let parent = &s.5[0];
        assert_eq!(placement("l2", parent, 1920, 100, 1280, 800), ("l2".into(), "l1".into(), 1, 100));
        assert_eq!(placement("l2", parent, -1280, 0, 1280, 800), ("l2".into(), "l1".into(), 3, 0));
        assert_eq!(placement("l2", parent, 300, 1080, 1280, 800), ("l2".into(), "l1".into(), 2, 300));
        assert_eq!(placement("l2", parent, 0, -800, 1280, 800), ("l2".into(), "l1".into(), 0, 0));
    }
}
