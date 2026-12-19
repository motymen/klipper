// Report a held button while the micro-controller is in shutdown
//
// Copyright (C) 2026  MOTI Dorfman
//
// This file may be distributed under the terms of the GNU GPLv3 license.

#include "basecmd.h" // oid_alloc
#include "board/gpio.h" // struct gpio_in
#include "board/misc.h" // timer_read_time
#include "command.h" // DECL_COMMAND
#include "sched.h" // DECL_TASK

// The normal "buttons" code is timer based and timers are cleared on
// a shutdown.  This code only runs while in a shutdown state and
// reports how long a button has been continuously pressed, so that
// the host can act on it (eg, issue a FIRMWARE_RESTART).

struct shutdown_button {
    struct gpio_in pin;
    uint32_t rest_ticks, last_check, press_time;
    uint8_t invert, pressed;
};

void
command_config_shutdown_button(uint32_t *args)
{
    struct shutdown_button *sb = oid_alloc(
        args[0], command_config_shutdown_button, sizeof(*sb));
    sb->pin = gpio_in_setup(args[1], args[2]);
    sb->invert = !!args[3];
    sb->rest_ticks = args[4];
}
DECL_COMMAND(command_config_shutdown_button,
             "config_shutdown_button oid=%c pin=%u pull_up=%c invert=%c"
             " rest_ticks=%u");

void
shutdown_button_shutdown(void)
{
    uint8_t oid;
    struct shutdown_button *sb;
    foreach_oid(oid, sb, command_config_shutdown_button) {
        sb->pressed = 0;
    }
}
DECL_SHUTDOWN(shutdown_button_shutdown);

void
shutdown_button_task(void)
{
    if (!sched_is_shutdown())
        return;
    uint32_t cur = timer_read_time();
    uint8_t oid;
    struct shutdown_button *sb;
    foreach_oid(oid, sb, command_config_shutdown_button) {
        if (cur - sb->last_check < sb->rest_ticks)
            continue;
        sb->last_check = cur;
        uint8_t pressed = !!gpio_in_read(sb->pin) ^ sb->invert;
        if (!pressed) {
            sb->pressed = 0;
            continue;
        }
        if (!sb->pressed) {
            sb->pressed = 1;
            sb->press_time = cur;
        }
        sendf("shutdown_button_state oid=%c held_ticks=%u"
              , oid, cur - sb->press_time);
    }
}
DECL_TASK(shutdown_button_task);
