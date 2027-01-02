#include "crashlog.h"

#include <Arduino.h>
#include <SD.h>
#include <esp_debug_helpers.h>
#include <esp_ota_ops.h>
#include <esp_private/panic_internal.h>
#include <esp_spi_flash.h>
#include <esp_system.h>
#include <freertos/xtensa_context.h>

#include "storage.h"

namespace {

constexpr uint32_t MARK = 0x5A0BC4A5;
constexpr int DEPTH = 24;

struct Record {
    uint32_t mark, core, cause, address, depth, heap;
    uint32_t stack[DEPTH];
    char reason[48], task[17];
};

// Hors de l'initialisation : ces deux-la gardent leur contenu d'un demarrage a l'autre
RTC_NOINIT_ATTR Record record;
RTC_NOINIT_ATTR char lastApp[24];

IRAM_ATTR void copy(char* to, const char* from, size_t size) {
    size_t i = 0;
    for (; from && from[i] && i + 1 < size; i++) to[i] = from[i];
    to[i] = 0;
}

// Adresse d'instruction a partir d'une adresse de retour de la pile (les bits hauts portent la fenetre)
IRAM_ATTR uint32_t instruction(uint32_t pc) { return (pc & 0x80000000 ? (pc & 0x3FFFFFFF) | 0x40000000 : pc); }

const char* reasonName(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_PANIC: return "plantage";
        case ESP_RST_INT_WDT: return "chien de garde des interruptions";
        case ESP_RST_TASK_WDT: return "chien de garde des taches";
        case ESP_RST_WDT: return "autre chien de garde";
        case ESP_RST_BROWNOUT: return "tension trop basse";
        default: return nullptr;
    }
}

}  // namespace

// L'editeur de liens fait passer le traitement des plantages par ici (-Wl,--wrap=esp_panic_handler). Rien qui
// alloue ni qui ecrive : seulement des copies en memoire
extern "C" void __real_esp_panic_handler(panic_info_t* info);
extern "C" IRAM_ATTR void __wrap_esp_panic_handler(panic_info_t* info) {
    const XtExcFrame* frame = static_cast<const XtExcFrame*>(info->frame);
    record.core = info->core;
    record.cause = frame ? frame->exccause : 0;
    record.address = frame ? frame->excvaddr : 0;
    record.depth = 0;
    record.reason[0] = record.task[0] = 0;
    record.mark = MARK;
    if (frame) {
        esp_backtrace_frame_t at = {};
        at.pc = frame->pc;
        at.sp = frame->a1;
        at.next_pc = frame->a0;
        record.stack[record.depth++] = instruction(at.pc);
        while (record.depth < DEPTH && at.next_pc) {
            const bool valid = esp_backtrace_get_next_frame(&at);
            record.stack[record.depth++] = instruction(at.pc);
            if (!valid) break;
        }
    }
    // Les textes sont en flash : a ne lire que si elle est accessible
    if (spi_flash_cache_enabled()) {
        copy(record.reason, info->reason, sizeof(record.reason));
        copy(record.task, pcTaskGetTaskName(xTaskGetCurrentTaskHandleForCPU(info->core)), sizeof(record.task));
    }
    __real_esp_panic_handler(info);
}

namespace CrashLog {

void entering(const char* app) { copy(lastApp, app, sizeof(lastApp)); }

void save() {
    const esp_reset_reason_t reason = esp_reset_reason();
    const char* name = reasonName(reason);
    const bool caught = record.mark == MARK && record.depth <= DEPTH;
    record.mark = 0;
    if (!name) {
        lastApp[0] = 0;
        return;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_LOG);
    const char* const path = ZAB_LOG "/crash.txt";
    File old = SD.open(path, FILE_READ);
    const bool full = old && old.size() > 16000;  // le journal ne grossit pas sans fin
    old.close();
    if (full) SD.remove(path);
    File log = SD.open(path, FILE_APPEND);
    if (!log) return;
    lastApp[sizeof(lastApp) - 1] = 0;
    char version[17];
    esp_ota_get_app_elf_sha256(version, sizeof(version));
    log.printf("--- %s\nversion %s\nappli %s\n", name, version, lastApp[0] ? lastApp : "(menu)");
    if (caught) {
        record.reason[sizeof(record.reason) - 1] = record.task[sizeof(record.task) - 1] = 0;
        log.printf("raison %s\ntache %s, coeur %u, exception %u, adresse 0x%08x\npile", record.reason, record.task,
                   unsigned(record.core), unsigned(record.cause), unsigned(record.address));
        for (uint32_t i = 0; i < record.depth; i++) log.printf(" 0x%08x", unsigned(record.stack[i]));
        log.print("\n");
    }
    log.close();
    lastApp[0] = 0;
}

}  // namespace CrashLog
