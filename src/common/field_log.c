// SPDX-License-Identifier: GPL-3.0-only

#include <common/field_log.h>
#include <arch/time.h>
#include <board/features.h>
#include <board/flash.h>
#include <board/flash_layout.h>
#include <common/macro.h>
#include <common/version.h>
#include <ec/bram.h>
#include <string.h>

// A single event in the field log - 2 bytes.
struct log_event
{
    // How much time elapsed since the last event, 8-bit floating-point format
    // produced by event_elapsed_8bit().
    uint8_t elapsed;
    // Event value - an enum Event or one of the board's events
    uint8_t event;
};

// This is the structure of the 128-byte field log.
//
// There is intentionally no checksum, as the intent is to diagnose sudden
// failures.  The current log never contains garbage once it's initialized
// after PoR.  The failed log might contain garbage, but the EC never needs to
// interpret it.
struct field_log
{
    // The event log contains significant events represented as log_events.
    // This is a ring buffer.
    struct log_event events[59];
    uint8_t battery_percent;   // Battery state of charge % or error indicator
    uint8_t field_log_version[3];   // 24-bit Git commit; little-endian (0 for dirty)
    // Offset of the next position to write in events.  It's needed in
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
const uint32_t FailedLogFlashAddr = DATA_FLASH_ADDRESS_FROM_END(2);

// Timestamp of last event
uint16_t last_timestamp = 0;

// Pack the elapsed time for an event into an 8-bit format, using 4 bits for the
// mantissa (plus an implicit 1 bit) and 4 bits for exponent.  This results in
// a range from 0 - 31.744 ms, which is ideal for EC events while still very
// compact.
uint8_t event_elapsed_8bit(uint16_t elapsed_ms) {
    // The top four bits are used for the mantissa (with an implied leading 1
    // bit), and the bottom four bits are used for the exponent (with exponent
    // 1111 indicating 'special' values like 0 and +INF).
    //
    // For example, normal values:
    //   [repr]    = [binary]     = [decimal]
    // * mmmm'eeee = 1.mmmm * 10^eeee
    // * 0000'0000 = 1.0000 * 10^0000 = 1.0 ms
    // * <fractional ms never occurs in practice>
    // * 0000'0001 = 1.0000 * 10^0001 = 2.0 ms
    // * 1000'0001 = 1.1000 * 10^0001 = 3.0 ms
    // * 0000'0010 = 1.0000 * 10^0010 = 4.0 ms
    // * 0100'0010 = 1.0100 * 10^0010 = 5.0 ms
    // * ...
    // * 1110'1110 = 1.1110 * 10^1110 = 30720 ms
    // * 1111'1110 = 1.1111 * 10^1110 = 31744 ms
    //
    // Special defined values:
    // * 0000'1111 = 0 ms
    // * 1111'1111 = +INF (used for >31744 ms)

    // 0 is not representable in a normal floating point value, it has a special
    // value.
    if (elapsed_ms == 0)
        return 0x0F;

    // For 32768 or larger, return +INF.  (31745-32767 round down to 31744.)
    if (elapsed_ms & 0x8000)
        return 0xFF;

    // Determine the exponent by shifting left until a bit is in the top
    // position.  This will always terminate with a valid exponent since we
    // checked for 32768+ and 0 already.
    uint8_t exp = 14;
    elapsed_ms <<= 1;
    while((elapsed_ms & 0x8000) == 0) {
        elapsed_ms <<= 1;
        --exp;
    }

    // Drop the implicit 1 bit and the lower bits we can't represent
    elapsed_ms &= 0x7800;
    // Return the top bits of elapsed_ms in the top nibble and exp in the bottom
    // nibble.
    return (elapsed_ms >> 7) | exp;
}

void field_log_init(void) {
#if LACK_RTC_WELL_BATTERY
    // This board lacks RTC well battery backup.  Unfortunately, that means the
    // field log can't store a sudden shutoff affecting the EC.  (Sudden
    // shutoffs affecting the SoC only are still OK.)
    //
    // The BRAM starts up with junk every time the EC comes on, so zero it.
    // Don't overwrite a potentially valid flash log with garbage from BRAM.
    memset(current_log, 0, sizeof(struct field_log));
#else
    // If the current log contains a failure, copy it to the failed log.
    // If the BRAM contains garbage, we might match this on garbage and copy
    // that to the failed log.  But in that case, both logs are garbage, so this
    // isn't harmful.
    if (current_log->status & FIELD_LOG_STATUS_RUNNING)
        field_log_failure();    // Can't trace an event yet, current log isn't ready

    // We will try to resume from the log's current write position if possible.
    // It's hard for customers to know whether to press Fn+X or not since the
    // EC can only capture some types of shutoffs automatically.  In case they
    // press Fn+X by mistake after the EC was reset, preserving the prior log
    // still keeps some information, so we might still be able to troubleshoot
    // the issue.
    //
    // It is possible as before that we might treat garbage data as a valid
    // prior log, but that doesn't harm anything.
    if(current_log->next_event < ARRAY_SIZE(current_log->events))
    {
        // Resume from here.  Just zero the other fields.
        current_log->status = 0;
        current_log->cur_file = 0;
        current_log->cur_line = 0;
    } else {
        // Current log must be garbage.  Start from scratch.
        memset(current_log, 0, sizeof(struct field_log));
    }
#endif

    // Battery status is initially unknown
    current_log->battery_percent = FieldLogBatteryUnknown;

    // Store the running EC version
    uint32_t version = field_log_version();
    current_log->field_log_version[0] = (uint8_t)(version); // Little-endian
    current_log->field_log_version[1] = (uint8_t)(version >> 8);
    current_log->field_log_version[2] = (uint8_t)(version >> 16);

    // The EC is running
    current_log->status |= FIELD_LOG_STATUS_RUNNING;

    // Initialize the time
    last_timestamp = time16_get();

    // Indicate a power-on event, but log the event directly as the console is
    // not initialized yet
    field_log_event(EventInfoPowerOn, FILE_DBG_ID, __LINE__);
}

void field_log_shutdown(void) {
    // No longer running, ready to shut down
    current_log->status &= ~FIELD_LOG_STATUS_RUNNING;
}

void field_log_update_battery(uint8_t battery_percent)
{
    current_log->battery_percent = battery_percent;
}

void field_log_location(uint16_t file, uint16_t line) {
    current_log->cur_file = file;
    current_log->cur_line = line;
}

void field_log_event(uint8_t event, uint16_t file, uint16_t line) {
    field_log_location(file, line);

    uint16_t now = time16_get();
    struct log_event __xdata *next_event = &current_log->events[current_log->next_event];
    next_event->elapsed = event_elapsed_8bit(now - last_timestamp);
    next_event->event = event;
    last_timestamp = now;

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

void field_log_1s_event(void) {
    // If no events occur for >65 seconds, the elapsed time would wrap around to
    // 0.  As a simple solution, if the time difference exceeds 32.768 s reduce
    // it to 32.768 s exactly.  The next elapsed time will still be +INF, and we
    // won't wrap to 0.
    uint16_t now = time16_get();
    if (now - last_timestamp >= 0x8000)
        last_timestamp = now - 0x8000;
}
