//! What the server tells, reduced to what the screen shows.
use serde_json::Value;
use std::io::{Read, Write};
use std::net::{TcpStream, ToSocketAddrs};
use std::time::Duration;

pub struct Session {
    pub name: String,
    pub state: String,
    pub quiet: f64, // seconds since it last did something
    pub activity: Vec<u64>,
    pub flying: usize,
}
pub struct Flight {
    pub scene: String,
    pub who: String,
    pub original: bool,
    pub elapsed: f64,
    pub typical: f64,
}
pub struct Machine {
    pub name: String,
    pub seats: usize,
    pub flying: usize,
    pub lost: bool,
}
pub struct State {
    pub alarms: Vec<(String, String)>, // kind, title
    pub sessions: Vec<Session>,
    pub flights: Vec<Flight>,
    pub waiting: usize,
    pub machines: Vec<Machine>,
    pub hours: Vec<(u64, u64)>,
    pub closed: Option<(u64, u64)>,
}

fn get(address: &str, path: &str) -> Result<Vec<u8>, Box<dyn std::error::Error>> {
    let to = address.to_socket_addrs()?.next().ok_or("no such address")?;
    let mut s = TcpStream::connect_timeout(&to, Duration::from_secs(4))?;
    s.set_read_timeout(Some(Duration::from_secs(10)))?;
    write!(s, "GET {path} HTTP/1.0\r\nHost: {address}\r\n\r\n")?;
    let mut all = Vec::new();
    s.read_to_end(&mut all)?;
    let cut = all.windows(4).position(|w| w == b"\r\n\r\n").ok_or("not an answer")?;
    let head = String::from_utf8_lossy(&all[..cut]).to_string();
    let code = head.split_whitespace().nth(1).unwrap_or("?").to_string();
    if code != "200" {
        return Err(format!("the server answered {code}").into());
    }
    Ok(all[cut + 4..].to_vec())
}

/// Text of others, without anything a terminal would obey.
fn text(v: &Value) -> String {
    v.as_str().unwrap_or("").chars().filter(|c| !c.is_control()).collect()
}
fn list(v: &Value) -> &[Value] {
    v.as_array().map(Vec::as_slice).unwrap_or(&[])
}
fn short(name: String) -> String {
    name.trim_start_matches("OpenBC ").to_string()
}

pub fn state(address: &str) -> Result<State, Box<dyn std::error::Error>> {
    let v: Value = serde_json::from_slice(&get(address, "/api/state")?)?;
    let now = v["now"].as_f64().unwrap_or(0.0);
    let silent: Vec<String> = list(&v["alarms"]).iter().filter_map(|a| a["key"].as_str()?.strip_prefix("silent:").map(String::from)).collect();
    let mut flights = Vec::new();
    let mut waiting = 0;
    for q in list(&v["flights"]["queues"]) {
        let who = short(text(if q["session"].is_string() { &q["session"] } else { &q["owner"] }));
        for j in list(&q["jobs"]) {
            match j["state"].as_str() {
                Some("run") => flights.push(Flight { scene: text(&j["scene"]), who: who.clone(), original: j["server"] == "stock", elapsed: j["elapsed"].as_f64().unwrap_or(0.0), typical: j["typical"].as_f64().unwrap_or(1.0).max(1.0) }),
                Some("wait") => waiting += 1,
                _ => {}
            }
        }
    }
    flights.sort_by(|a, b| (b.elapsed / b.typical).total_cmp(&(a.elapsed / a.typical)));
    let mut sessions: Vec<Session> = list(&v["sessions"])
        .iter()
        .map(|s| {
            let name = text(&s["short"]);
            let state = if silent.iter().any(|x| Some(x.as_str()) == s["name"].as_str()) {
                "no answer"
            } else {
                match s["status"].as_str() {
                    Some("busy" | "shell") => "at work",
                    Some("waiting") => "waits for you",
                    Some("ended") => "ended",
                    _ => "rests",
                }
            };
            Session { flying: flights.iter().filter(|f| f.who == name).count(), name, state: state.into(), quiet: (now - s["last"].as_f64().unwrap_or(now)).max(0.0), activity: list(&s["activity"]).iter().map(|x| x.as_u64().unwrap_or(0)).collect() }
        })
        .collect();
    sessions.sort_by(|a, b| a.name.to_lowercase().cmp(&b.name.to_lowercase()));
    let machines = list(&v["farm"]["machines"])
        .iter()
        .map(|m| Machine { name: if m["name"] == "this-pc" { "here".into() } else { text(&m["name"]) }, seats: m["slots"].as_u64().unwrap_or(0) as usize, flying: m["flying"].as_u64().unwrap_or(0) as usize, lost: now - m["heard"].as_f64().unwrap_or(0.0) > 180.0 })
        .collect();
    let known = v["flights"]["on_record"].as_u64().unwrap_or(0) > 0;
    Ok(State {
        alarms: list(&v["alarms"]).iter().map(|a| (text(&a["kind"]), text(&a["title"]))).collect(),
        sessions,
        flights,
        waiting,
        machines,
        hours: if known { list(&v["flights"]["per_hour"]).iter().map(|h| (h[0].as_u64().unwrap_or(0), h[1].as_u64().unwrap_or(0))).collect() } else { vec![] },
        closed: v["records"]["closed"].as_u64().zip(v["records"]["checks"].as_u64()),
    })
}
