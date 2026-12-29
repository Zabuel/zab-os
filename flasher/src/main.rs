#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod device;
mod image;

use std::path::PathBuf;
use std::sync::mpsc::{Receiver, Sender, channel};
use std::time::{Duration, SystemTime};

use eframe::egui;

use device::{Device, Event, Port};
use image::{Companions, ImageKind, Plan};

struct Firmware {
    path: PathBuf,
    data: Vec<u8>,
    companions: Option<Companions>,
    modified: Option<SystemTime>,
    kind: Result<ImageKind, String>,
}

impl Firmware {
    fn load(path: PathBuf) -> Result<Self, String> {
        let meta = std::fs::metadata(&path).map_err(|e| e.to_string())?;
        if meta.len() > 16 * 1024 * 1024 {
            return Err("File too large for a Cardputer.".into());
        }
        let data = std::fs::read(&path).map_err(|e| e.to_string())?;
        let companions = match (
            std::fs::read(path.with_file_name("bootloader.bin")),
            std::fs::read(path.with_file_name("partitions.bin")),
        ) {
            (Ok(bootloader), Ok(partitions)) => Some(Companions { bootloader, partitions }),
            _ => None,
        };
        let kind = image::classify(&data);
        Ok(Self { path, data, companions, modified: meta.modified().ok(), kind })
    }

    fn changed_on_disk(&self) -> bool {
        std::fs::metadata(&self.path).and_then(|m| m.modified()).ok() != self.modified
    }
}

#[derive(Default)]
struct App {
    ports: Vec<Port>,
    selected: Option<String>,
    firmware: Option<Firmware>,
    device: Option<Device>,
    accepted: bool,
    erase_launcher: bool,
    events: Option<Receiver<Event>>,
    burning: bool,
    progress: Option<f32>,
    status: String,
    error: bool,
}

fn kilo(bytes: u32) -> String {
    format!("{:.0} KB", bytes as f64 / 1024.0)
}

impl App {
    fn new() -> Self {
        let mut app = Self::default();
        app.refresh_ports();
        app
    }

    fn refresh_ports(&mut self) {
        self.ports = device::list_ports();
        if !self.ports.iter().any(|p| Some(&p.name) == self.selected.as_ref()) {
            // Selection automatique seulement s'il n'y a qu'un ESP32
            let mut esp = self.ports.iter().filter(|p| p.is_espressif());
            self.selected = match (esp.next(), esp.next()) {
                (Some(p), None) => Some(p.name.clone()),
                _ => None,
            };
        }
        self.forget_device();
    }

    fn forget_device(&mut self) {
        self.device = None;
        self.accepted = false;
        self.erase_launcher = false;
    }

    fn port(&self) -> Option<Port> {
        self.ports.iter().find(|p| Some(&p.name) == self.selected.as_ref()).cloned()
    }

    fn say(&mut self, message: impl Into<String>, error: bool) {
        self.status = message.into();
        self.error = error;
    }

    fn start(&mut self, ctx: &egui::Context, job: impl FnOnce(&Sender<Event>) + Send + 'static) {
        let (tx, rx) = channel();
        self.events = Some(rx);
        let ctx = ctx.clone();
        std::thread::spawn(move || {
            job(&tx);
            ctx.request_repaint();
        });
    }

    fn poll(&mut self) {
        let Some(rx) = self.events.take() else { return };
        loop {
            match rx.try_recv() {
                Ok(Event::Status(s)) => self.say(s, false),
                Ok(Event::Progress(p)) => self.progress = Some(p),
                Ok(Event::DeviceRead(d)) => {
                    self.device = Some(d);
                    self.say("Device read.", false);
                    return;
                }
                Ok(Event::Done) => {
                    self.burning = false;
                    self.forget_device();
                    self.progress = Some(1.0);
                    self.say("Done : firmware written and verified.", false);
                    return;
                }
                Ok(Event::Failed(e)) => {
                    self.burning = false;
                    self.forget_device();
                    self.progress = None;
                    self.say(e, true);
                    return;
                }
                Err(std::sync::mpsc::TryRecvError::Empty) => break,
                Err(std::sync::mpsc::TryRecvError::Disconnected) => {
                    self.burning = false;
                    self.say("Operation interrupted.", true);
                    return;
                }
            }
        }
        self.events = Some(rx);
    }

    fn plan(&self) -> Option<Result<Plan, String>> {
        let (firmware, device) = (self.firmware.as_ref()?, self.device.as_ref()?);
        Some(image::plan(
            &firmware.data,
            firmware.companions.as_ref(),
            device.flash_size,
            &device.partitions,
            self.erase_launcher,
        ))
    }

    fn pick_file(&mut self) {
        let Some(path) = rfd::FileDialog::new().add_filter("Firmware", &["bin"]).pick_file() else {
            return;
        };
        self.accepted = false;
        self.erase_launcher = false;
        self.progress = None;
        match Firmware::load(path) {
            Ok(f) => {
                self.firmware = Some(f);
                self.say("", false);
            }
            Err(e) => {
                self.firmware = None;
                self.say(e, true);
            }
        }
    }

    fn burn(&mut self, ctx: &egui::Context, plan: Plan) {
        let (Some(port), Some(device), Some(firmware)) =
            (self.port(), self.device.clone(), self.firmware.as_ref())
        else {
            return;
        };
        if firmware.changed_on_disk() {
            let path = firmware.path.clone();
            self.firmware = Firmware::load(path).ok();
            self.accepted = false;
            self.say("The file has changed : check it and confirm again.", true);
            return;
        }
        self.burning = true;
        self.progress = None;
        self.say("Connecting...", false);
        self.start(ctx, move |events| {
            let event = match device::burn(&port, &device, &plan, events) {
                Ok(()) => Event::Done,
                Err(e) => Event::Failed(e),
            };
            let _ = events.send(event);
        });
    }

    fn port_section(&mut self, ui: &mut egui::Ui) {
        ui.heading("1. COM port");
        ui.horizontal(|ui| {
            let current = self.port().map_or("Choose a port".to_string(), |p| p.label);
            let before = self.selected.clone();
            egui::ComboBox::from_id_salt("port").width(320.0).selected_text(current).show_ui(ui, |ui| {
                for port in &self.ports {
                    ui.selectable_value(&mut self.selected, Some(port.name.clone()), &port.label);
                }
            });
            if before != self.selected {
                self.forget_device();
            }
            if ui.button("Refresh").clicked() {
                self.refresh_ports();
            }
        });
    }

    fn file_section(&mut self, ui: &mut egui::Ui) {
        ui.heading("2. Firmware");
        if ui.button("Choose a .bin file").clicked() {
            self.pick_file();
        }
        let Some(f) = &self.firmware else { return };
        ui.label(f.path.display().to_string());
        match &f.kind {
            Ok(ImageKind::Merged) => ui.label("Full image"),
            Ok(ImageKind::App) if f.companions.is_some() => {
                ui.label("Application, with bootloader.bin and partitions.bin alongside")
            }
            Ok(ImageKind::App) => ui.label("Application only"),
            Err(e) => ui.colored_label(egui::Color32::RED, e),
        };
    }

    fn space_section(&mut self, ui: &mut egui::Ui, ctx: &egui::Context) {
        ui.heading("3. Space");
        let port = self.port();
        if ui
            .add_enabled(port.is_some(), egui::Button::new("Read device (restarts it)"))
            .clicked()
        {
            let port = port.unwrap();
            self.forget_device();
            self.progress = None;
            self.say("Reading...", false);
            self.start(ctx, move |events| {
                let event = match device::read_device(&port) {
                    Ok(d) => Event::DeviceRead(d),
                    Err(e) => Event::Failed(e),
                };
                let _ = events.send(event);
            });
        }
        if let Some(f) = &self.firmware {
            ui.label(format!("File size : {}", kilo(f.data.len() as u32)));
        }
        let Some(device) = &self.device else { return };
        ui.label(format!("{} - flash memory : {}", device.description, kilo(device.flash_size)));
        if image::has_launcher(&device.partitions) {
            ui.label("M5Launcher detected.");
        }
        egui::Grid::new("partitions").striped(true).show(ui, |ui| {
            ui.strong("Partition");
            ui.strong("Type");
            ui.strong("Address");
            ui.strong("Size");
            ui.end_row();
            for p in &device.partitions {
                ui.label(&p.name);
                ui.label(p.type_name());
                ui.monospace(format!("{:#08x}", p.offset));
                ui.label(kilo(p.size));
                ui.end_row();
            }
        });
        let used: u64 = device.partitions.iter().map(|p| p.size as u64).sum();
        ui.label(format!(
            "Outside partitions (boot included): {}",
            kilo((device.flash_size as u64).saturating_sub(used) as u32)
        ));
    }

    fn burn_section(&mut self, ui: &mut egui::Ui, ctx: &egui::Context) {
        ui.heading("4. Write");
        let can_erase = self.device.as_ref().is_some_and(|d| image::has_launcher(&d.partitions))
            && self.firmware.as_ref().is_some_and(|f| {
                f.kind == Ok(ImageKind::Merged) || f.companions.is_some()
            });
        if can_erase
            && ui
                .checkbox(&mut self.erase_launcher, "Full install (erases M5Launcher)")
                .changed()
        {
            self.accepted = false;
        }
        match self.plan() {
            None => {
                ui.label("Choose a file and read the device.");
            }
            Some(Err(e)) => {
                ui.colored_label(egui::Color32::RED, e);
            }
            Some(Ok(plan)) => {
                let (name, size) = &plan.target;
                let ratio = plan.image_size as f32 / *size as f32;
                ui.add(egui::ProgressBar::new(ratio).text(format!(
                    "{} of {} in {name}, {} left",
                    kilo(plan.image_size),
                    kilo(*size),
                    kilo(size - plan.image_size)
                )));
                for w in &plan.writes {
                    ui.monospace(format!("{:#08x}  {}", w.offset, w.label));
                }
                ui.colored_label(egui::Color32::from_rgb(230, 150, 0), &plan.warning);
                ui.checkbox(&mut self.accepted, "I understand, write to the Cardputer");
                if ui.add_enabled(self.accepted, egui::Button::new("Burn")).clicked() {
                    self.burn(ctx, plan);
                }
            }
        }
    }
}

impl eframe::App for App {
    fn ui(&mut self, ui: &mut egui::Ui, _frame: &mut eframe::Frame) {
        let ctx = ui.ctx().clone();
        self.poll();
        // Fermer la fenetre pendant l'ecriture laisserait un firmware incomplet
        if self.burning && ctx.input(|i| i.viewport().close_requested()) {
            ctx.send_viewport_cmd(egui::ViewportCommand::CancelClose);
        }
        let busy = self.events.is_some();
        if busy {
            ctx.request_repaint_after(Duration::from_millis(100));
        }

        egui::CentralPanel::default().show(ui, |ui| {
            egui::ScrollArea::vertical().auto_shrink(false).show(ui, |ui| {
                ui.add_enabled_ui(!busy, |ui| {
                    self.port_section(ui);
                    ui.separator();
                });
                ui.add_enabled_ui(!busy, |ui| {
                    self.file_section(ui);
                    ui.separator();
                    self.space_section(ui, &ctx);
                    ui.separator();
                    self.burn_section(ui, &ctx);
                });
                if let Some(p) = self.progress {
                    ui.add(egui::ProgressBar::new(p).show_percentage());
                }
                if self.error {
                    ui.colored_label(egui::Color32::RED, &self.status);
                } else {
                    ui.label(&self.status);
                }
            });
        });
    }
}

fn main() -> eframe::Result {
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default().with_inner_size([520.0, 640.0]),
        ..Default::default()
    };
    eframe::run_native("Cardputer Flasher", options, Box::new(|_| Ok(Box::new(App::new()))))
}
