#pragma once

#define VSLOP_STAGE      "a"
#define VSLOP_STAGE_NAME "Alpha"
#define VSLOP_MAJOR      0
#define VSLOP_PHASE      2
#define VSLOP_REVISION   0

#define VSLOP_STR_HELPER(x) #x
#define VSLOP_STR(x) VSLOP_STR_HELPER(x)

#define VSLOP_VERSION_STRING \
    VSLOP_STAGE VSLOP_STR(VSLOP_MAJOR) "." VSLOP_STR(VSLOP_PHASE) "." VSLOP_STR(VSLOP_REVISION)

#define VSLOP_REPO_OWNER "zozogame1"
#define VSLOP_REPO_NAME  "VsLop"
#define VSLOP_REPO_URL   "https://github.com/zozogame1/VsLop"