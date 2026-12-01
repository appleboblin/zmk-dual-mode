/*
 * Flash layout for the boot stub (SPEC §5.2), from the board's
 * include/dual_mode/layouts/<board>.h, which scripts/build_stub.sh passes
 * with -include.
 */

#pragma once

#ifndef DM_STUB_BASE
#error "no board layout: build with scripts/build_stub.sh, which includes include/dual_mode/layouts/<board>.h"
#endif

#define STUB_BASE ((uint32_t)DM_STUB_BASE)
#define MODE_BASE ((uint32_t)DM_MODE_BASE)
#define CENTRAL_BASE ((uint32_t)DM_CENTRAL_BASE)
#define CENTRAL_SIZE ((uint32_t)DM_CENTRAL_SIZE)
#define PERIPHERAL_BASE ((uint32_t)DM_PERIPHERAL_BASE)
#define PERIPHERAL_SIZE ((uint32_t)DM_PERIPHERAL_SIZE)

/* The initial stack pointer sits one past the end of RAM. */
#define RAM_BASE ((uint32_t)DM_RAM_BASE)
#define RAM_END ((uint32_t)DM_RAM_END)
