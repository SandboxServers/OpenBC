//! Mission control in a terminal. It asks the page's own server for its state, which anybody at
//! home may read, and changes nothing. `mission-terminal --help` tells the rest.
mod look;
mod read;

use ratatui::crossterm::event::{self, Event, KeyCode, KeyEventKind};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

const HELP: &str = "mission-terminal [ADDRESS] [--picture FILE.svg [WIDTHxHEIGHT]]

  ADDRESS     where mission control answers (127.0.0.1:8791)
  --picture   draw one picture into a file and end

  up, down    choose a session      c   next colour      q   end";

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if args.iter().any(|a| a == "--help" || a == "-h") {
        println!("{HELP}");
        return Ok(());
    }
    let mut address = "127.0.0.1:8791".to_string();
    let mut picture: Option<(String, u16, u16)> = None;
    let mut i = 0;
    while i < args.len() {
        if args[i] == "--picture" {
            let file = args.get(i + 1).ok_or("--picture needs a file")?.clone();
            let size = args.get(i + 2).and_then(|s| s.split_once('x')).and_then(|(w, h)| Some((w.parse().ok()?, h.parse().ok()?)));
            i += if size.is_some() { 2 } else { 1 };
            let (w, h) = size.unwrap_or((150, 44));
            picture = Some((file, w, h));
        } else {
            address = args[i].trim_start_matches("http://").trim_end_matches('/').to_string();
        }
        i += 1;
    }

    if let Some((file, w, h)) = picture {
        let mut screen = look::Screen { state: Some(read::state(&address)?), ..Default::default() };
        screen.sweep = 1.1;
        let mut t = ratatui::Terminal::new(ratatui::backend::TestBackend::new(w, h))?;
        t.draw(|f| look::draw(f, &mut screen))?;
        std::fs::write(&file, look::svg(t.backend().buffer()))?;
        return Ok(());
    }

    // One thread asks, so that a slow answer never stops the radar.
    let shared: Arc<Mutex<(Option<read::State>, Option<String>)>> = Arc::default();
    let to = shared.clone();
    let from = address.clone();
    std::thread::spawn(move || loop {
        let got = read::state(&from);
        if let Ok(mut s) = to.lock() {
            match got {
                Ok(state) => *s = (Some(state), None),
                Err(e) => s.1 = Some(e.to_string()),
            }
        }
        std::thread::sleep(Duration::from_secs(5));
    });

    let mut terminal = ratatui::init();
    let mut screen = look::Screen::default();
    let begin = Instant::now();
    let end = loop {
        if let Ok(mut s) = shared.lock() {
            if let Some(state) = s.0.take() {
                screen.take(state);
            }
            screen.trouble = s.1.clone();
        }
        screen.sweep = begin.elapsed().as_secs_f64() * 0.9;
        if let Err(e) = terminal.draw(|f| look::draw(f, &mut screen)) {
            break Err(e);
        }
        match event::poll(Duration::from_millis(66)) {
            Ok(false) => continue,
            Err(e) => break Err(e),
            Ok(true) => {}
        }
        match event::read() {
            Ok(Event::Key(k)) if k.kind == KeyEventKind::Press => match k.code {
                KeyCode::Char('q') | KeyCode::Esc => break Ok(()),
                KeyCode::Down | KeyCode::Char('j') => screen.step(1),
                KeyCode::Up | KeyCode::Char('k') => screen.step(-1),
                KeyCode::Char('c') => screen.colour += 1,
                _ => {}
            },
            Err(e) => break Err(e),
            _ => {}
        }
    };
    ratatui::restore();
    end.map_err(Into::into)
}
