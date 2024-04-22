// SPDX-License-Identifier: GPL-3.0-only

#include <common/field_log.h>
#include <board/flash.h>
#include <common/macro.h>
#include <ec/bram.h>
#include <string.h>

// This is the structure of the 64-byte field log.
//
// There is intentionally no checksum, as the intent is to diagnose sudden
// failures.  The current log never contains garbage once it's initialized
// after PoR.  The failed log might contain garbage, but the EC never needs to
// interpret it.
struct field_log
{
    // The event log contains significant events represented as enum Event
    // values.  This is a ring buffer.
    enum Event events[58];
    // offset of the next position to write in events.  It's needed in
    // postmortem debugging as well so we know where the log ended.
    uint8_t next_event;
    // status bits; FIELD_LOG_STATUS_* below.
    uint8_t status;
    // identifier for the current file - the first 2 bytes of the sha256sum of
    // the file path relative to the repo root.  scripts/show_debug_ids.sh
    // displays these IDs.
    uint16_t cur_file;
    uint16_t cur_line;
};

// The EC is running; it does not expect to shut down.  This is cleared when the
// EC is ready to shut down (by shutting off the power latch), so it should not
// be set in the current log during init.
#define FIELD_LOG_STATUS_RUNNING (1<<0)

// Current activity is written to the current log, which is initialized after
// PoR.  Both logs are in EC BRAM.  (All targets have unused EC BRAM here, but
// this could be moved out to a strategy if future targets need to handle this
// differently.)
struct field_log __xdata *current_log = (struct field_log __xdata *)(&BRAM[0]);
// The failed log contains the log from the last failure, so it can survive
// normal shutdowns and be collected from the OS.  If initialization sees a
// failed log in the current log (the EC reset unexpectedly) it is copied to the
// failed log.  If a failure occurs that does not reset the EC, the current log
// is copied to the failed log then.
//
// The failed log is held in the second-to-last sector of flash, so we can use
// the whole top BRAM for the current log, yet still persist the failed log
// through EC resets.  (The keymap already has the last sector.)
const uint32_t FailedLogFlashAddr = 0x1F800;

void field_log_init(void) {
    // If the current log contains a failure, copy it to the failed log.
    // If the BRAM contains garbage, we might match this on garbage and copy
    // that to the failed log.  But in that case, both logs are garbage, so this
    // isn't harmful.
    if (current_log->status & FIELD_LOG_STATUS_RUNNING)
        field_log_failure();    // Can't trace an event yet, current log isn't ready

    // Initialize the current log
    memset(current_log, 0, sizeof(struct field_log));

    // The EC is running
    current_log->status |= FIELD_LOG_STATUS_RUNNING;

    // Indicate a power-on event, but log the event directly as the console is
    // not initialized yet
    field_log_event(EventInfoPowerOn, FILE_DBG_ID, __LINE__);
}

void field_log_shutdown(void) {
    // No longer running, ready to shut down
    current_log->status &= ~FIELD_LOG_STATUS_RUNNING;
}

void field_log_location(uint16_t file, uint16_t line) {
    current_log->cur_file = file;
    current_log->cur_line = line;
}

void field_log_event(uint8_t event, uint16_t file, uint16_t line) {
    field_log_location(file, line);
    current_log->events[current_log->next_event] = event;
    ++current_log->next_event;
    if(current_log->next_event == ARRAY_SIZE(current_log->events))
        current_log->next_event = 0;
}

void field_log_failure() {
    // Store the failure log by copying the current log to the failed log
    flash_erase(FailedLogFlashAddr);
    flash_write(FailedLogFlashAddr, (uint8_t*)current_log, sizeof(struct field_log));
}

void field_log_copy(bool current, uint8_t __xdata *buffer) {
    struct field_log __xdata *dest = (struct field_log __xdata *)buffer;
    if (current)
        *dest = *current_log;
    else
        flash_read(FailedLogFlashAddr, (uint8_t*)buffer, sizeof(struct field_log));
}
