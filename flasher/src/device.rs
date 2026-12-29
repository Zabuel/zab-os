//! Dialogue avec le Cardputer par le port serie (bibliotheque espflash).

use std::sync::mpsc::Sender;

use espflash::connection::{Connection, ResetAfterOperation, ResetBeforeOperation};
use espflash::flasher::Flasher;
use espflash::image_format::Segment;
use espflash::target::{Chip, ProgressCallbacks};
use serialport::{SerialPortType, UsbPortInfo};

use crate::image::{self, Partition, Plan};

pub const ESPRESSIF_VID: u16 = 0x303A;

#[derive(Debug, Clone)]
pub struct Port {
    pub name: String,
    pub label: String,
    pub usb: Option<UsbPortInfo>,
}

impl Port {
    pub fn is_espressif(&self) -> bool {
        self.usb.as_ref().is_some_and(|u| u.vid == ESPRESSIF_VID)
    }
}

pub fn list_ports() -> Vec<Port> {
    serialport::available_ports()
        .unwrap_or_default()
        .into_iter()
        .map(|p| {
            let usb = match p.port_type {
                SerialPortType::UsbPort(info) => Some(info),
                _ => None,
            };
            let label = match &usb {
                Some(u) if u.vid == ESPRESSIF_VID => format!("{} - Cardputer / ESP32", p.port_name),
                Some(u) => format!(
                    "{} - {}",
                    p.port_name,
                    u.product.clone().unwrap_or_else(|| format!("USB {:04X}:{:04X}", u.vid, u.pid))
                ),
                None => p.port_name.clone(),
            };
            Port { name: p.port_name, label, usb }
        })
        .collect()
}

#[derive(Debug, Clone, PartialEq)]
pub struct Device {
    pub description: String,
    pub flash_size: u32,
    pub partitions: Vec<Partition>,
}

pub enum Event {
    Status(String),
    Progress(f32),
    DeviceRead(Device),
    Done,
    Failed(String),
}

fn connect(port: &Port) -> Result<Flasher, String> {
    let serial = serialport::new(&port.name, 115_200)
        .open_native()
        .map_err(|e| format!("Cannot open {} (already in use?): {e}", port.name))?;
    let usb = port.usb.clone().ok_or("This port is not a USB port.")?;
    let connection = Connection::new(
        serial,
        usb,
        ResetAfterOperation::HardReset,
        ResetBeforeOperation::DefaultReset,
        115_200,
    );
    Flasher::connect(connection, true, true, false, Some(Chip::Esp32s3), Some(921_600)).map_err(|e| {
        format!(
            "Connexion impossible : {e}. Débranchez, maintenez le bouton G0, \
             rebranchez, puis rafraîchissez la liste des ports."
        )
    })
}

fn read(flasher: &mut Flasher) -> Result<Device, String> {
    let info = flasher.device_info().map_err(|e| e.to_string())?;
    let path = std::env::temp_dir().join(format!("cardputer-table-{}.bin", std::process::id()));
    let result = flasher
        .read_flash(image::PARTITION_TABLE_OFFSET as u32, 0x1000, 0x1000, 64, path.clone())
        .map_err(|e| format!("Reading the partition table : {e}"))
        .and_then(|_| std::fs::read(&path).map_err(|e| e.to_string()));
    let _ = std::fs::remove_file(&path);
    Ok(Device {
        description: format!(
            "{} - MAC {}",
            info.chip,
            info.mac_address.unwrap_or_else(|| "?".into())
        ),
        flash_size: info.flash_size.size(),
        partitions: image::parse_partitions(&result?),
    })
}

/// Redemarre le Cardputer sur son firmware.
fn restart(flasher: &mut Flasher) {
    let chip = flasher.chip();
    let _ = flasher.connection().reset_after(true, chip);
}

pub fn read_device(port: &Port) -> Result<Device, String> {
    let mut flasher = connect(port)?;
    let device = read(&mut flasher);
    restart(&mut flasher);
    device
}

struct Progress<'a> {
    events: &'a Sender<Event>,
    labels: Vec<(u32, &'static str)>,
    label: &'static str,
    total: usize,
}

impl ProgressCallbacks for Progress<'_> {
    fn init(&mut self, addr: u32, total: usize) {
        self.label = self.labels.iter().find(|l| l.0 == addr).map_or("data", |l| l.1);
        self.total = total.max(1);
        let _ = self.events.send(Event::Status(format!("Writing : {}", self.label)));
        let _ = self.events.send(Event::Progress(0.0));
    }
    fn update(&mut self, current: usize) {
        let _ = self.events.send(Event::Progress(current as f32 / self.total as f32));
    }
    fn verifying(&mut self) {
        let _ = self.events.send(Event::Status(format!("Verifying : {}", self.label)));
    }
    fn finish(&mut self, _skipped: bool) {}
}

/// Ecrit le plan accepte par l'utilisateur, si l'appareil n'a pas change.
pub fn burn(port: &Port, expected: &Device, plan: &Plan, events: &Sender<Event>) -> Result<(), String> {
    let mut flasher = connect(port)?;
    let result = read(&mut flasher).and_then(|device| {
        if device != *expected {
            return Err("The device has changed since it was read. Read it again.".into());
        }
        let segments: Vec<Segment> = plan
            .writes
            .iter()
            .map(|w| Segment { addr: w.offset, data: w.data.as_slice().into() })
            .collect();
        let mut progress = Progress {
            events,
            labels: plan.writes.iter().map(|w| (w.offset, w.label)).collect(),
            label: "",
            total: 1,
        };
        flasher
            .write_bins_to_flash(&segments, &mut progress)
            .map_err(|e| format!("Write failed : {e}. Flash again."))
    });
    restart(&mut flasher);
    result
}
