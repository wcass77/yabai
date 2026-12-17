unsigned char __src_osax_payload[1];
unsigned int __src_osax_payload_len;
unsigned char __src_osax_loader[1];
unsigned int __src_osax_loader_len;

#include "../../src/manifest.m"

#define TEST_SIG(name) bool test_##name(void)
typedef TEST_SIG(function);

#define TEST_FUNC(name, code) static TEST_SIG(name) { char *test_name = #name; bool result = true; {code} return result; }
#define TEST_CHECK(r, e) if ((r) != (e)) { printf("                   \e[1;33m%s\e[m\e[1;31m#%d %s == %s\e[m \e[1;31m(%d == %d)\e[m\n", test_name, __LINE__, #r, #e, r, e); result = false; }

#include "area.c"
#include "bsp.c"
#include "scroll.c"
#include "exec.c"

#define TEST_ENTRY(name) { #name, test_##name },
#define TEST_LIST                                              \
    TEST_ENTRY(display_area_is_in_direction)                   \
    TEST_ENTRY(closest_display_in_direction)                   \
    TEST_ENTRY(bsp_insert_orders_above_zoomed_sibling)       \
    TEST_ENTRY(bsp_focus_successor_covers_removed_area)        \
    TEST_ENTRY(scroll_window_order_navigation)                 \
    TEST_ENTRY(scroll_viewport_centering_and_edge_peek)        \
    TEST_ENTRY(scroll_flush_moves_incoming_columns_first)      \
    TEST_ENTRY(scroll_notifications_match_padded_and_peeking_columns) \
    TEST_ENTRY(scroll_border_batch_tracks_only_moving_columns) \
    TEST_ENTRY(scroll_focus_index_after_removal)               \
    TEST_ENTRY(scroll_focus_state_is_idempotent)               \
    TEST_ENTRY(scroll_step_rejects_unsupported_directions)     \
    TEST_ENTRY(scroll_background_insert_preserves_focus)        \
    TEST_ENTRY(scroll_focused_insert_updates_focus)             \
    TEST_ENTRY(scroll_warp_moves_in_both_directions)           \
    TEST_ENTRY(scroll_warp_preserves_unmoved_focus)             \
    TEST_ENTRY(scroll_focus_successor_is_centered_column)       \
    TEST_ENTRY(display_local_user_space_navigation)             \
    TEST_ENTRY(display_local_user_space_navigation_wrappers)    \
    TEST_ENTRY(exec_without_inherited_fds_closes_client_sockets)

static struct {
    char *name;
    test_function *func;
} tests[] = {
    TEST_LIST
};

int main(int argc, char **argv)
{
    int succeeded = 0;
    int failed = 0;
    int total = array_count(tests);
    printf("\e[1;34m -- Running %d tests\e[m\n\n", total);

    uint64_t cpu_freq  = read_cpu_freq();
    uint64_t begin_tsc = read_cpu_timer();

    for (int i = 0; i < total; ++i) {
        uint64_t tsc = read_cpu_timer();
        bool result = tests[i].func();
        double ms_elapsed = 1000.0 * (double)(read_cpu_timer() - tsc) / (double)cpu_freq;

        printf("(%0.4fms) %s \e[1;33m%s\e[m\n", ms_elapsed, result ? "\e[1;32msuccess\e[m" : " \e[1;31mfailed\e[m", tests[i].name);
        if (result) ++succeeded; else ++failed;
    }

    double ms_elapsed = 1000.0 * (double)(read_cpu_timer() - begin_tsc) / (double)cpu_freq;
    printf("\n\e[1;34m -- Completed (%0.4fms)\e[m\n", ms_elapsed);
    printf("\t%d \e[1;32msucceeded\e[m\n", succeeded);
    printf("\t%d \e[1;31mfailed\e[m\n", failed);
    printf("\t%d \e[1;33mtotal\e[m\n", total);

    return total == succeeded ? EXIT_SUCCESS : EXIT_FAILURE;
}
