// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_VERSION_H
#define _COMMON_VERSION_H

const char * board();
const char * version();
// 24-bit Git commit prefix (or 0 for dirty build) used as compact version in
// field log
uint32_t field_log_version();

#endif // _COMMON_VERSION_H
