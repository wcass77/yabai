// Compiled against the patched JankyBorders sources by build-scroll-borders.sh.
#include "border.c"

struct settings g_settings;
mach_port_t g_server_port;
static CFStringRef window_title;
static int title_queries;

CGError SLSCopyWindowProperty(int cid, uint32_t wid, CFStringRef key, CFTypeRef* value)
{
    assert(cid == 1 && wid == 2 && CFEqual(key, CFSTR("kCGSWindowTitle")));
    ++title_queries;
    *value = window_title ? CFRetain(window_title) : NULL;
    return kCGErrorSuccess;
}

int main(void)
{
    struct border border = { .cid = 1, .target_wid = 2, .inner_radius = 10 };
    CGRect strip = CGRectMake(545, 93, 380, 40);
    CGRect desktop = CGRectMake(0, 0, 1440, 900);

    assert(!border_check_too_small(&border, strip));
    border.horizon_client = true;
    assert(!border_check_too_small(&border, desktop));
    assert(title_queries == 0);
    assert(border_check_too_small(&border, strip));
    window_title = CFSTR("");
    assert(border_check_too_small(&border, strip));
    window_title = CFSTR("Remote session");
    assert(!border_check_too_small(&border, strip));
    window_title = NULL;
    strip.size.height = 50;
    assert(border_check_too_small(&border, strip));
    strip.size.height = 51;
    assert(!border_check_too_small(&border, strip));
    assert(title_queries == 4);
    puts("Horizon border regression checks passed");
}
