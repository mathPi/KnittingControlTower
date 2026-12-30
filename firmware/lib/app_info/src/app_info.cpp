#include "app_info.h"

#define KCT_STR_(x) #x
#define KCT_STR(x) KCT_STR_(x)

namespace app_info {

const char* productName() {
    return "Knitting Control Tower";
}

const char* versionString() {
    return KCT_STR(KCT_VERSION_MAJOR) "." KCT_STR(KCT_VERSION_MINOR) "." KCT_STR(KCT_VERSION_PATCH);
}

}  // namespace app_info
