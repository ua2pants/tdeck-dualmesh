// SPDX-License-Identifier: MIT
// T.A.S.K. Deck – firmware version and project information (shown on the "About" page in Settings > System).
// Based on DualMesh by GeekGarage (MIT).
// Bump DM_FW_VERSION for every release (semantic version). DM_GIT_REV is set by
// tools/git_rev.py at build time (short commit hash, "+" = uncommitted changes).
#pragma once

#define DM_PRODUCT_NAME "T.A.S.K. Deck"
#define DM_FW_VERSION "3.2.2"
#ifndef DM_GIT_REV
#define DM_GIT_REV "unknown"
#endif
#define DM_AUTHOR "T.A.S.K. Project (ua2pants)"
#define DM_PROJECT_URL "https://github.com/ua2pants/task-deck"
#define DM_PROJECT_URL_SHORT "github.com/ua2pants/task-deck"
#define DM_LICENSE "MIT"
// The bug report page (docs/rapport/ via GitHub Pages).
#define DM_REPORT_URL "https://ua2pants.github.io/task-deck/rapport/"
#define DM_REPORT_URL_SHORT "ua2pants.github.io/task-deck/rapport"
