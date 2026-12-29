//! The screen: a radar in the middle of things, the rest around it.
use crate::read::{Session, State};
use ratatui::buffer::Buffer;
use ratatui::layout::{Constraint, Layout, Rect};
use ratatui::style::{Color, Modifier, Style};
use ratatui::symbols::Marker;
use ratatui::text::{Line, Span};
use ratatui::widgets::canvas::{Canvas, Circle, Line as Stroke, Points};
use ratatui::widgets::{Block, BorderType, Paragraph, Sparkline};
use ratatui::Frame;
use std::f64::consts::TAU;

#[derive(Default)]
pub struct Screen {
    pub state: Option<State>,
    pub trouble: Option<String>,
    pub sweep: f64,
    pub chosen: usize,
    pub colour: usize,
}
impl Screen {
    /// A new picture. The one chosen stays chosen, wherever it stands now; when it is gone, the place does.
    pub fn take(&mut self, new: State) {
        let old = self.state.as_ref().and_then(|s| s.sessions.get(self.chosen)).map(|s| s.name.clone());
        if let Some(i) = old.and_then(|name| new.sessions.iter().position(|s| s.name == name)) {
            self.chosen = i;
        }
        self.state = Some(new);
    }
    pub fn step(&mut self, by: i32) {
        let n = self.state.as_ref().map_or(0, |s| s.sessions.len()) as i32;
        if n > 0 {
            self.chosen = (self.chosen as i32 + by).rem_euclid(n) as usize;
        }
    }
}

/// Phosphor: green, amber, ice.
const TUBES: [(u8, u8, u8); 3] = [(90, 255, 150), (255, 186, 70), (120, 215, 255)];
const RED: Color = Color::Rgb(255, 92, 74);
const YELLOW: Color = Color::Rgb(255, 222, 90);
const GLASS: Color = Color::Rgb(5, 12, 9);

fn glow(tube: (u8, u8, u8), k: f64) -> Color {
    let k = k.clamp(0.0, 1.0);
    let f = |v: u8, g: u8| (g as f64 + (v as f64 - g as f64) * k) as u8;
    Color::Rgb(f(tube.0, 5), f(tube.1, 12), f(tube.2, 9))
}
fn bearing(name: &str, i: usize, n: usize) -> f64 {
    // Even places round the clock, moved a little by the name: no two on top of each other.
    let h = name.bytes().fold(7u32, |h, b| h.wrapping_mul(31).wrapping_add(b as u32));
    (i as f64 + (h % 100) as f64 / 250.0) / n.max(1) as f64 * TAU
}
/// Ten seconds at the middle, a minute, ten, an hour and more at the edge.
fn range(quiet: f64) -> f64 {
    ((quiet.max(8.0) / 8.0).log10() / 2.9).clamp(0.0, 1.0) * 82.0 + 12.0
}
fn span(s: f64) -> String {
    match s {
        s if s < 90.0 => format!("{s:.0} s"),
        s if s < 5400.0 => format!("{:.0} min", s / 60.0),
        s if s < 172800.0 => format!("{:.1} h", s / 3600.0),
        s => format!("{:.0} d", s / 86400.0),
    }
}
fn clip(s: &str, n: usize) -> String {
    if s.chars().count() <= n { s.into() } else { s.chars().take(n.saturating_sub(1)).chain(['…']).collect() }
}

pub fn draw(f: &mut Frame, s: &mut Screen) {
    let tube = TUBES[s.colour % TUBES.len()];
    let all = f.area();
    f.render_widget(Block::new().style(Style::new().bg(GLASS).fg(glow(tube, 0.8))), all);
    let Some(state) = &s.state else {
        let say = s.trouble.as_deref().map_or("Listening…".to_string(), |t| format!("Mission control does not answer: {t}"));
        f.render_widget(Paragraph::new(say).centered(), Rect { y: all.height / 2, height: 1.min(all.height), ..all });
        return;
    };
    s.chosen = s.chosen.min(state.sessions.len().saturating_sub(1));
    let alarm_rows = state.alarms.iter().filter(|a| a.0 != "watch").count().clamp(1, 4) as u16;
    let [top, middle, foot] = Layout::vertical([Constraint::Length(alarm_rows + 2), Constraint::Min(12), Constraint::Length(1)]).areas(all);
    alarms(f, top, state, tube);
    if all.width >= 100 {
        let [left, right] = Layout::horizontal([Constraint::Min(50), Constraint::Length((all.width / 3).clamp(44, 58))]).areas(middle);
        radar(f, left, state, s, tube);
        side(f, right, state, s, tube);
    } else {
        let [up, down] = Layout::vertical([Constraint::Percentage(52), Constraint::Percentage(48)]).areas(middle);
        radar(f, up, state, s, tube);
        side(f, down, state, s, tube);
    }
    let keys = if let Some(t) = &s.trouble { Span::styled(format!(" No answer now ({t}); this picture is old. "), Style::new().bg(RED).fg(Color::Black)) } else if let Some(late) = state.late { Span::styled(format!(" The last report is {} old, and so is this picture. ", span(late)), Style::new().bg(YELLOW).fg(Color::Black)) } else { Span::styled(" up/down choose   c colour   q end", Style::new().fg(glow(tube, 0.5))) };
    f.render_widget(Paragraph::new(keys), foot);
}

fn frame(title: String, tube: (u8, u8, u8)) -> Block<'static> {
    Block::bordered().border_type(BorderType::Rounded).border_style(Style::new().fg(glow(tube, 0.28))).title(Span::styled(format!(" {title} "), Style::new().fg(glow(tube, 1.0)).add_modifier(Modifier::BOLD)))
}

fn alarms(f: &mut Frame, at: Rect, state: &State, tube: (u8, u8, u8)) {
    let loud: Vec<_> = state.alarms.iter().filter(|a| a.0 != "watch").collect();
    let watch = state.alarms.len() - loud.len();
    let title = match (loud.len(), watch) {
        _ if state.late.is_some() => "As it was at the last report".to_string(),
        (0, 0) => "All is well".to_string(),
        (0, w) => format!("All is well, {w} worth a look"),
        (n, 0) => format!("{n} need attention"),
        (n, w) => format!("{n} need attention, {w} worth a look"),
    };
    let room = at.width.saturating_sub(16) as usize;
    let lines: Vec<Line> = if loud.is_empty() && state.late.is_some() {
        vec![Line::from("  Not known how things are now.")]
    } else if loud.is_empty() {
        vec![Line::from("  Nothing is broken and nothing waits for you.")]
    } else {
        loud.iter().take(4).map(|(k, t)| {
            let (mark, c) = if k == "you" { (" ◆ YOU    ", YELLOW) } else { (" ▲ BROKEN ", RED) };
            Line::from(vec![Span::styled(mark, Style::new().fg(c).add_modifier(Modifier::BOLD)), Span::styled(clip(t, room), Style::new().fg(glow(tube, 0.95)))])
        }).collect()
    };
    f.render_widget(Paragraph::new(lines).block(frame(title, tube).border_style(Style::new().fg(if loud.is_empty() { glow(tube, 0.28) } else if loud[0].0 == "you" { YELLOW } else { RED }))), at);
}

fn radar(f: &mut Frame, at: Rect, state: &State, s: &Screen, tube: (u8, u8, u8)) {
    let work = state.sessions.iter().filter(|x| x.state == "at work").count();
    let block = frame(format!("{work} of {} sessions at work", state.sessions.len()), tube).title_bottom(Line::styled(" nearer the middle: heard from more lately ", Style::new().fg(glow(tube, 0.5))).right_aligned());
    let inside = block.inner(at);
    // A braille cell is 2 by 4 dots, and a cell about twice as tall as wide.
    let (w, h) = (inside.width as f64 * 2.0, inside.height as f64 * 4.0);
    let (bx, by) = if w > h { (105.0 * w / h.max(1.0), 105.0) } else { (105.0, 105.0 * h / w.max(1.0)) };
    let turn = s.sweep % TAU;
    let n = state.sessions.len();
    let place = |i: usize, x: &Session| { let (a, r) = (bearing(&x.name, i, n), range(x.quiet)); (a, r * a.cos(), r * a.sin()) };
    let canvas = Canvas::default().block(block).marker(Marker::Braille).background_color(GLASS).x_bounds([-bx, bx]).y_bounds([-by, by]).paint(|c| {
        // The tail of the beam first, then the rings and the names on top of it.
        for k in 0..46 {
            let a = turn - k as f64 * 0.016;
            c.draw(&Stroke::new(0.0, 0.0, 100.0 * a.cos(), 100.0 * a.sin(), glow(tube, 0.62 * (1.0 - k as f64 / 46.0).powi(2) + 0.02)));
        }
        c.layer();
        for (r, k) in [(range(60.0), 0.24), (range(600.0), 0.24), (range(3600.0), 0.24), (100.0, 0.5)] {
            c.draw(&Circle { x: 0.0, y: 0.0, radius: r, color: glow(tube, k) });
        }
        for k in 0..36 {
            let a = k as f64 / 36.0 * TAU;
            let from = if k % 9 == 0 { 90.0 } else { 96.0 };
            c.draw(&Stroke::new(from * a.cos(), from * a.sin(), 100.0 * a.cos(), 100.0 * a.sin(), glow(tube, 0.5)));
        }
        c.layer();
        for (r, t) in [(range(60.0), "1 min"), (range(600.0), "10 min"), (range(3600.0), "1 h")] {
            c.print(0.8, r, Span::styled(t, Style::new().fg(glow(tube, 0.5))));
        }
        for (i, x) in state.sessions.iter().enumerate() {
            let (a, px, py) = place(i, x);
            // Bright when the beam has just passed, never quite gone.
            let since = (turn - a).rem_euclid(TAU) / TAU;
            let light = if x.state == "rests" || x.state == "ended" { 0.34 + 0.2 * (1.0 - since).powi(3) } else { 0.6 + 0.4 * (1.0 - since).powi(3) };
            let colour = match x.state.as_str() { "no answer" => RED, "waits for you" => YELLOW, _ => glow(tube, light) };
            let busy: u64 = x.activity.iter().rev().take(6).sum();
            let size = 1.2 + (busy as f64).sqrt() * 0.42;
            for q in 1..=4 {
                c.draw(&Circle { x: px, y: py, radius: size * q as f64 / 4.0, color: colour });
            }
            for k in 0..x.flying.min(12) {
                let b = s.sweep * 1.5 + k as f64 / x.flying.min(12) as f64 * TAU;
                c.draw(&Points { coords: &[(px + (size + 3.5) * b.cos(), py + (size + 3.5) * b.sin())], color: glow(tube, 1.0) });
            }
        }
        c.layer();
        let cell = 2.0 * bx / inside.width.max(1) as f64;
        for (i, x) in state.sessions.iter().enumerate() {
            let (_, px, py) = place(i, x);
            let style = match x.state.as_str() { "no answer" => Style::new().fg(RED), "waits for you" => Style::new().fg(YELLOW), "at work" => Style::new().fg(glow(tube, 0.95)), _ => Style::new().fg(glow(tube, 0.5)) };
            let style = if i == s.chosen { style.add_modifier(Modifier::REVERSED) } else { style };
            let wide = x.name.chars().count() as f64 * cell;
            let left = if px < 0.0 { px - wide - 6.0 } else { px + 6.0 };
            c.print(left.clamp(-bx + cell, (bx - wide - cell).max(-bx + cell)), py, Span::styled(x.name.clone(), style));
        }
    });
    f.render_widget(canvas, at);
}

fn side(f: &mut Frame, at: Rect, state: &State, s: &Screen, tube: (u8, u8, u8)) {
    let seats = state.machines.iter().filter(|m| m.seats > 0 || m.lost).count() as u16;
    let [one, day, mach, fly] = Layout::vertical([Constraint::Length(6), Constraint::Length(6), Constraint::Length(seats + 2), Constraint::Min(4)]).areas(at);
    let dim = Style::new().fg(glow(tube, 0.55));
    if let Some(x) = state.sessions.get(s.chosen) {
        let block = frame(x.name.clone(), tube);
        let inside = block.inner(one);
        f.render_widget(block, one);
        let [words, line, note] = Layout::vertical([Constraint::Length(1), Constraint::Length(2), Constraint::Length(1)]).areas(inside);
        f.render_widget(Paragraph::new(format!("{}, heard {} ago{}", x.state, span(x.quiet), if x.flying > 0 { format!(", {} flying", x.flying) } else { String::new() })), words);
        // Twelve hours into the width there is.
        let n = line.width.max(1) as usize;
        let fit: Vec<u64> = (0..n).map(|i| { let (a, b) = (i * x.activity.len() / n, ((i + 1) * x.activity.len() / n).max(i * x.activity.len() / n + 1)); x.activity.get(a..b.min(x.activity.len())).map_or(0, |v| v.iter().max().copied().unwrap_or(0)) }).collect();
        f.render_widget(Sparkline::default().data(&fit).style(Style::new().fg(glow(tube, 0.9))), line);
        f.render_widget(Paragraph::new("its last 12 hours").style(dim), note);
    }
    let landed: u64 = state.hours.iter().map(|h| h.0 + h.1).sum();
    let lost: u64 = state.hours.iter().map(|h| h.1).sum();
    let block = frame(if state.hours.is_empty() { "Flights in a day: not read yet".into() } else { format!("{landed} flights in a day, {lost} lost") }, tube);
    let inside = block.inner(day);
    f.render_widget(block, day);
    let [bars, far] = Layout::vertical([Constraint::Length(3), Constraint::Length(1)]).areas(inside);
    let each = (bars.width as usize / state.hours.len().max(1)).max(1);
    let wide: Vec<u64> = state.hours.iter().flat_map(|h| std::iter::repeat_n(h.0 + h.1, each)).collect();
    f.render_widget(Sparkline::default().data(&wide).style(Style::new().fg(glow(tube, 0.7))), bars);
    if let Some((c, n)) = state.closed {
        let room = far.width.saturating_sub(24) as usize;
        let on = room * c as usize / n.max(1) as usize;
        f.render_widget(Paragraph::new(Line::from(vec![Span::styled("━".repeat(on), Style::new().fg(glow(tube, 1.0))), Span::styled("━".repeat(room - on), Style::new().fg(glow(tube, 0.22))), Span::raw(format!(" {c} of {n} checks closed"))])), far);
    }
    let rows: Vec<Line> = state.machines.iter().filter(|m| m.seats > 0 || m.lost).map(|m| {
        let name = Span::raw(format!("{:<9}", clip(&m.name, 8)));
        if m.lost { return Line::from(vec![name, Span::styled("▲ not heard from", Style::new().fg(RED))]); }
        let over = m.flying.saturating_sub(m.seats);
        Line::from(vec![name, Span::styled("■ ".repeat(m.flying.min(m.seats)), Style::new().fg(glow(tube, 1.0))), Span::styled("■ ".repeat(over), Style::new().fg(YELLOW)), Span::styled("· ".repeat(m.seats.saturating_sub(m.flying)), dim)])
    }).collect();
    f.render_widget(Paragraph::new(rows).block(frame("Machines and their seats".into(), tube)), mach);
    let block = frame(format!("{} in the air, {} waiting", state.flights.len(), state.waiting), tube);
    let room = block.inner(fly);
    let bar = (room.width as usize).saturating_sub(37).clamp(4, 24);
    let hidden = state.flights.len().saturating_sub(room.height as usize);
    let shown = if hidden > 0 { (room.height as usize).saturating_sub(1) } else { state.flights.len() };
    let mut rows: Vec<Line> = state.flights.iter().take(shown).map(|x| {
        let part = x.elapsed / x.typical;
        let on = ((part.min(1.0)) * bar as f64) as usize;
        let c = if x.elapsed > (3.0 * x.typical).max(600.0) { RED } else if part > 1.15 { YELLOW } else { glow(tube, 0.85) };
        Line::from(vec![Span::raw(format!("{:<15}", clip(&x.scene, 14))), Span::styled(if x.original { "original " } else { "ours     " }, dim), Span::styled("█".repeat(on), Style::new().fg(c)), Span::styled("░".repeat(bar - on), Style::new().fg(glow(tube, 0.25))), Span::styled(format!(" {:>7}", span(x.elapsed)), Style::new().fg(c))])
    }).collect();
    if hidden > 0 { rows.push(Line::styled(format!("and {} more", state.flights.len() - shown), dim)); }
    f.render_widget(Paragraph::new(rows).block(block), fly);
}

/// The screen as a picture.
pub fn svg(b: &Buffer) -> String {
    let (cw, ch) = (9, 19);
    let css = |c: Color, or: &str| match c { Color::Rgb(r, g, b) => format!("#{r:02x}{g:02x}{b:02x}"), Color::Black => "#000".into(), _ => or.into() };
    let mut out = format!("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 {} {}\" font-family=\"Cascadia Mono, Consolas, monospace\" font-size=\"15\"><rect width=\"100%\" height=\"100%\" fill=\"#050c09\"/>", b.area.width as usize * cw, b.area.height as usize * ch);
    for y in 0..b.area.height {
        for x in 0..b.area.width {
            let c = &b[(x, y)];
            let (mut fg, mut bg) = (css(c.fg, "#48c878"), css(c.bg, "#050c09"));
            if c.modifier.contains(Modifier::REVERSED) { std::mem::swap(&mut fg, &mut bg); }
            let (px, py) = (x as usize * cw, y as usize * ch);
            if bg != "#050c09" { out += &format!("<rect x=\"{px}\" y=\"{py}\" width=\"{cw}\" height=\"{ch}\" fill=\"{bg}\"/>"); }
            let t = c.symbol();
            if t.trim().is_empty() || t == "\u{2800}" { continue; }
            // Dots are drawn as dots: not every font has them.
            let code = t.chars().next().map_or(0, |c| c as u32);
            if (0x2800..0x2900).contains(&code) {
                for (bit, dx, dy) in [(0, 0, 0), (1, 0, 1), (2, 0, 2), (3, 1, 0), (4, 1, 1), (5, 1, 2), (6, 0, 3), (7, 1, 3)] {
                    if code >> bit & 1 == 1 { out += &format!("<circle cx=\"{}\" cy=\"{}\" r=\"1.5\" fill=\"{fg}\"/>", px as f64 + 2.25 + dx as f64 * 4.5, py as f64 + 2.4 + dy as f64 * 4.75); }
                }
                continue;
            }
            let t = t.replace('&', "&amp;").replace('<', "&lt;");
            out += &format!("<text x=\"{px}\" y=\"{}\" fill=\"{fg}\"{}>{t}</text>", py + 14, if c.modifier.contains(Modifier::BOLD) { " font-weight=\"700\"" } else { "" });
        }
    }
    out + "</svg>"
}

#[cfg(test)]
mod tests {
    use super::*;

    fn state(names: &[&str]) -> State {
        let sessions = names.iter().map(|n| Session { name: n.to_string(), state: String::new(), quiet: 0.0, activity: vec![], flying: 0 }).collect();
        State { late: None, alarms: vec![], sessions, flights: vec![], waiting: 0, machines: vec![], hours: vec![], closed: None }
    }
    #[test]
    fn who_is_chosen_stays_chosen() {
        let mut s = Screen { state: Some(state(&["Beta", "Delta"])), chosen: 1, ..Default::default() };
        s.take(state(&["Alpha", "Beta", "Delta"]));
        assert_eq!(s.chosen, 2);
        s.take(state(&["Alpha", "Beta", "Echo"]));
        assert_eq!(s.chosen, 2);
    }
}
