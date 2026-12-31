#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
use std::{env, path::PathBuf};
use tauri::{WebviewUrl, WebviewWindowBuilder, WebviewWindow};

#[tauri::command]
fn report(window: WebviewWindow, mode: String, w: u32, h: u32, first: u32, end: u32) {
    if (mode == "empty" || mode == "list") && w <= 8192 && h <= 8192 && first <= end && end <= 10000 {
        let _ = window.set_title(&format!("KUI Compare / {mode} / ready {w}x{h} first {first} end {end}"));
    }
}
fn main() {
    let mut mode = "list";
    let mut data: Option<PathBuf> = None;
    let mut args = env::args().skip(1);
    while let Some(arg) = args.next() {
        if arg == "--empty" { mode = "empty"; }
        else if arg == "--data-dir" { data = args.next().map(PathBuf::from); }
    }
    let Some(dir) = data else { return; };
    if !dir.is_absolute() || std::fs::create_dir_all(&dir).is_err() { return; }
    let init = format!("window.__KUI_MODE = '{mode}';");
    tauri::Builder::default()
        .invoke_handler(tauri::generate_handler![report])
        .setup(move |app| {
            WebviewWindowBuilder::new(app, "main", WebviewUrl::App("index.html".into()))
                .title("KUI Compare / starting")
                .inner_size(600.0, 400.0)
                .data_directory(dir.clone())
                .initialization_script(init.clone())
                .build()?;
            Ok(())
        })
        .run(tauri::generate_context!())
        .expect("benchmark host failed");
}
