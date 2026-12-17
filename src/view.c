extern int g_connection;
extern mach_port_t g_bs_port;
extern struct display_manager g_display_manager;
extern struct space_manager g_space_manager;
extern struct window_manager g_window_manager;

#define INSERT_FEEDBACK_WIDTH 2
#define INSERT_FEEDBACK_RADIUS 9
void insert_feedback_show(struct window_node *node)
{
    CFTypeRef frame_region;
    CGRect frame = {{node->area.x, node->area.y},{node->area.w, node->area.h}};
    CGSNewRegionWithRect(&frame, &frame_region);
    frame.origin.x = 0; frame.origin.y = 0;

    if (!node->feedback_window.id) {
        uint64_t tags = (1ULL << 1) | (1ULL << 9);
        CFTypeRef empty_region = CGRegionCreateEmptyRegion();
        SLSNewWindowWithOpaqueShapeAndContext(g_connection, 2, frame_region, empty_region, 13, &tags, 0, 0, 64, &node->feedback_window.id, NULL);
        CFRelease(empty_region);

        sls_window_disable_shadow(node->feedback_window.id);
        SLSSetWindowResolution(g_connection, node->feedback_window.id, 1.0f);
        SLSSetWindowOpacity(g_connection, node->feedback_window.id, 0);
        SLSSetWindowLevel(g_connection, node->feedback_window.id, window_level(node->window_order[0]));
        SLSSetWindowSubLevel(g_connection, node->feedback_window.id, window_sub_level(node->window_order[0]));
        node->feedback_window.context = SLWindowContextCreate(g_connection, node->feedback_window.id, 0);
        CGContextSetLineWidth(node->feedback_window.context, INSERT_FEEDBACK_WIDTH);
        CGContextSetRGBFillColor(node->feedback_window.context,
                                   g_window_manager.insert_feedback_color.r,
                                   g_window_manager.insert_feedback_color.g,
                                   g_window_manager.insert_feedback_color.b,
                                   g_window_manager.insert_feedback_color.a*0.25f);
        CGContextSetRGBStrokeColor(node->feedback_window.context,
                                   g_window_manager.insert_feedback_color.r,
                                   g_window_manager.insert_feedback_color.g,
                                   g_window_manager.insert_feedback_color.b,
                                   g_window_manager.insert_feedback_color.a);
        SLSDisableUpdate(g_connection);
        CGContextClearRect(node->feedback_window.context, frame);
        CGContextFlush(node->feedback_window.context);
        SLSReenableUpdate(g_connection);
        SLSOrderWindow(g_connection, node->feedback_window.id, 1, node->window_order[0]);
        table_add(&g_window_manager.insert_feedback, &node->window_order[0], node);
        if (!workspace_is_macos_sequoia() && !workspace_is_macos_tahoe()) {
            update_window_notifications();
        }
    }

    CGFloat clip_x, clip_y, clip_w, clip_h;
    CGFloat midx = CGRectGetMidX(frame);
    CGFloat midy = CGRectGetMidY(frame);

    switch (node->insert_dir) {
    case DIR_NORTH: {
        clip_x = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_y = midy - 0.5f * INSERT_FEEDBACK_WIDTH;
        clip_w = INSERT_FEEDBACK_WIDTH;
        clip_h = INSERT_FEEDBACK_WIDTH;
    } break;
    case DIR_EAST: {
        clip_x = midx - 0.5f * INSERT_FEEDBACK_WIDTH;
        clip_y = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_w = INSERT_FEEDBACK_WIDTH;
        clip_h = INSERT_FEEDBACK_WIDTH;
    } break;
    case DIR_SOUTH: {
        clip_x = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_y = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_w = INSERT_FEEDBACK_WIDTH;
        clip_h = -midy + INSERT_FEEDBACK_WIDTH;
    } break;
    case DIR_WEST: {
        clip_x = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_y = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_w = -midx + INSERT_FEEDBACK_WIDTH;
        clip_h = INSERT_FEEDBACK_WIDTH;
    } break;
    case STACK: {
        clip_x = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_y = -0.5f * INSERT_FEEDBACK_WIDTH;
        clip_w = INSERT_FEEDBACK_WIDTH;
        clip_h = INSERT_FEEDBACK_WIDTH;
    } break;
    }

    CGRect rect = (CGRect) {{ 0.5f*INSERT_FEEDBACK_WIDTH, 0.5f*INSERT_FEEDBACK_WIDTH }, { frame.size.width - INSERT_FEEDBACK_WIDTH, frame.size.height - INSERT_FEEDBACK_WIDTH }};
    CGRect fill = CGRectInset(rect, 0.5f*INSERT_FEEDBACK_WIDTH, 0.5f*INSERT_FEEDBACK_WIDTH);
    CGRect clip = { { rect.origin.x + clip_x, rect.origin.y + clip_y }, { rect.size.width + clip_w, rect.size.height + clip_h } };
    CGPathRef path = CGPathCreateWithRoundedRect(rect, cgrect_clamp_x_radius(rect, INSERT_FEEDBACK_RADIUS), cgrect_clamp_y_radius(rect, INSERT_FEEDBACK_RADIUS), NULL);

    SLSDisableUpdate(g_connection);
    SLSSetWindowShape(g_connection, node->feedback_window.id, 0.0f, 0.0f, frame_region);
    CGContextClearRect(node->feedback_window.context, frame);
    CGContextClipToRect(node->feedback_window.context, clip);
    CGContextFillRect(node->feedback_window.context, fill);
    CGContextAddPath(node->feedback_window.context, path);
    CGContextStrokePath(node->feedback_window.context);
    CGContextResetClip(node->feedback_window.context);
    CGContextFlush(node->feedback_window.context);
    SLSReenableUpdate(g_connection);
    CGPathRelease(path);
    CFRelease(frame_region);
}

void insert_feedback_destroy(struct window_node *node)
{
    if (node->feedback_window.id) {
        table_remove(&g_window_manager.insert_feedback, &node->window_order[0]);

        if (!workspace_is_macos_sequoia() && !workspace_is_macos_tahoe()) {
            update_window_notifications();
        }

        SLSOrderWindow(g_connection, node->feedback_window.id, 0, 0);
        CGContextRelease(node->feedback_window.context);
        SLSReleaseWindow(g_connection, node->feedback_window.id);
        memset(&node->feedback_window, 0, sizeof(struct feedback_window));
    }
}

static inline struct area area_from_cgrect(CGRect rect)
{
    return (struct area) { rect.origin.x, rect.origin.y, rect.size.width, rect.size.height };
}

static inline CGPoint area_max_point(struct area area)
{
    return (CGPoint) { area.x + area.w - 1, area.y + area.h - 1 };
}

static inline enum window_node_child window_node_get_child(struct window_node *node)
{
    return node->child != CHILD_NONE ? node->child : g_space_manager.window_placement;
}

static inline enum window_node_split window_node_get_split(struct view *view, struct window_node *node)
{
    if (node->split != SPLIT_NONE) return node->split;

    if (view->split_type != SPLIT_NONE) {
        if (view->split_type != SPLIT_AUTO) {
            return view->split_type;
        }
    } else if (g_space_manager.split_type != SPLIT_AUTO) {
        return g_space_manager.split_type;
    }

    return node->area.w >= node->area.h ? SPLIT_Y : SPLIT_X;
}

static inline float window_node_get_ratio(struct window_node *node)
{
    return in_range_ii(node->ratio, 0.1f, 0.9f) ? node->ratio : g_space_manager.split_ratio;
}

static inline int window_node_get_gap(struct view *view)
{
    return view_check_flag(view, VIEW_ENABLE_GAP) ? view->window_gap : 0;
}

static inline bool view_is_scroll_layout(struct view *view)
{
    return view->layout == VIEW_SCROLL;
}

static inline int scroll_column_count(struct view *view)
{
    return buf_len(view->scroll.column_list);
}

static int scroll_view_find_column_index(struct view *view, uint32_t window_id)
{
    for (int i = 0; i < scroll_column_count(view); ++i) {
        if (view->scroll.column_list[i].window_id == window_id) return i;
    }

    return -1;
}

static float scroll_view_total_width(struct view *view)
{
    int count = scroll_column_count(view);
    if (!count) return 0.0f;

    struct scroll_column *last = &view->scroll.column_list[count - 1];
    return last->x + last->w;
}

static int scroll_view_focus_index_after_removal(int count, int removed_index, int current_focus_index)
{
    int next_count = count - 1;
    if (next_count <= 0) return -1;
    if (!in_range_ie(current_focus_index, 0, count)) return min(removed_index, next_count - 1);
    if (removed_index == current_focus_index) return min(removed_index, next_count - 1);
    if (removed_index < current_focus_index) return current_focus_index - 1;
    return current_focus_index;
}

static void scroll_view_center_on_index(struct view *view, int index)
{
    int count = scroll_column_count(view);
    if (!count || !in_range_ie(index, 0, count)) {
        view->scroll.viewport_x = 0.0f;
        view->scroll.focused_index = -1;
        return;
    }

    struct scroll_column *column = &view->scroll.column_list[index];
    float max_viewport_x = max(0.0f, scroll_view_total_width(view) - view->scroll.area.w);
    float viewport_x = column->x + (column->w * 0.5f) - (view->scroll.area.w * 0.5f);
    view->scroll.viewport_x = clampf_range(viewport_x, 0.0f, max_viewport_x);
    view->scroll.focused_index = index;
}

static float scroll_view_adjust_window_x(struct scroll_view *scroll, struct scroll_column *column)
{
    float fx = scroll->area.x + column->x - scroll->viewport_x;
    float area_min_x = scroll->area.x;
    float area_max_x = scroll->area.x + scroll->area.w;

    if (fx + column->w <= area_min_x) {
        fx = area_min_x - column->w + VIEW_SCROLL_EDGE_PEEK;
    } else if (fx >= area_max_x) {
        fx = area_max_x - VIEW_SCROLL_EDGE_PEEK;
    }

    return fx;
}

static void scroll_view_update(struct view *view)
{
    view->scroll.focus_changed = false;
    uint32_t did = space_display_id(view->sid);
    CGRect frame = display_bounds_constrained(did, false);
    view->scroll.area = area_from_cgrect(frame);

    if (view_check_flag(view, VIEW_ENABLE_PADDING)) {
        view->scroll.area.x += view->left_padding;
        view->scroll.area.w -= (view->left_padding + view->right_padding);
        view->scroll.area.y += view->top_padding;
        view->scroll.area.h -= (view->top_padding + view->bottom_padding);
    }

    float default_width = max(1.0f, floorf(view->scroll.area.w * g_space_manager.split_ratio));
    int gap = window_node_get_gap(view);
    float x = 0.0f;

    for (int i = 0; i < scroll_column_count(view); ++i) {
        struct scroll_column *column = &view->scroll.column_list[i];
        if (column->width < 1.0f) column->width = default_width;

        column->x = x;
        column->y = 0.0f;
        column->w = column->width;
        column->h = view->scroll.area.h;
        x += column->w + gap;
    }

    if (!scroll_column_count(view)) {
        view->scroll.viewport_x = 0.0f;
        view->scroll.focused_index = -1;
    } else if (!in_range_ie(view->scroll.focused_index, 0, scroll_column_count(view))) {
        int index = view->scroll.focused_index < 0 ? 0 : scroll_column_count(view) - 1;
        scroll_view_center_on_index(view, index);
    } else {
        scroll_view_center_on_index(view, view->scroll.focused_index);
    }

    view_set_flag(view, VIEW_IS_VALID);
    view_set_flag(view, VIEW_IS_DIRTY);
}

struct area view_scroll_column_area(struct view *view, int index)
{
    struct scroll_column *column = &view->scroll.column_list[index];
    return (struct area) {
        .x = scroll_view_adjust_window_x(&view->scroll, column),
        .y = view->scroll.area.y + column->y,
        .w = column->w,
        .h = column->h
    };
}

static int scroll_view_flush_index(struct view *view, int i)
{
    // Move incoming columns first. AX writes to different apps can land on
    // different display frames even with WindowServer updates disabled.
    return view->scroll.viewport_x > view->scroll.flushed_viewport_x ? scroll_column_count(view) - 1 - i : i;
}

static void scroll_view_apply_area(struct window *window, struct area area)
{
    // The AX event cache can still describe the previous viewport during rapid reversals.
    CGRect frame;
    if (SLSGetWindowBounds(g_connection, window->id, &frame) != kCGErrorSuccess ||
        !CGSizeEqualToSize(frame.size, CGSizeMake(area.w, area.h))) {
        window_manager_set_window_frame(window, area.x, area.y, area.w, area.h);
        return;
    }

    CGPoint origin = CGPointMake(roundf(area.x), roundf(area.y));
    if (CGPointEqualToPoint(frame.origin, origin)) return;

    // AX position changes can be presented out of order across apps. Move the
    // window group directly when possible, but avoid reassigning it to another
    // display when an edge peek straddles two screens.
    uint32_t display_count = 0;
    CGRect target = { origin, frame.size };
    if (CGGetDisplaysWithRect(target, 0, NULL, &display_count) == kCGErrorSuccess && display_count == 1 &&
        scripting_addition_move_window(window->id, origin.x, origin.y) &&
        SLSGetWindowBounds(g_connection, window->id, &frame) == kCGErrorSuccess &&
        CGPointEqualToPoint(frame.origin, origin)) return;

    AX_ENHANCED_UI_WORKAROUND(window->application->ref, {
        window_manager_move_window(window, area.x, area.y);
    });
}

// Optional extension to JankyBorders' animation port. Stock builds ignore
// this payload. Neither message may block the window manager on the renderer.
struct scroll_border_message
{
    uint32_t event;
    uint32_t focus;
    uint32_t count;
    uint32_t windows[512];
};

static bool scroll_view_border_message(struct view *view, struct scroll_border_message *msg)
{
    struct scroll_view *scroll = &view->scroll;
    int count = scroll_column_count(view);
    if (!scroll->focus_changed || scroll->viewport_x == scroll->flushed_viewport_x ||
        !in_range_ie(scroll->focused_index, 0, count)) return false;

    struct scroll_view previous = *scroll;
    previous.viewport_x = scroll->flushed_viewport_x;
    msg->event = 0x53435231; // SCR1
    msg->focus = scroll->column_list[scroll->focused_index].window_id;
    msg->count = 0;
    for (int i = 0; i < count; ++i) {
        struct scroll_column *column = &scroll->column_list[i];
        if (scroll_view_adjust_window_x(&previous, column) == scroll_view_adjust_window_x(scroll, column)) continue;
        if (msg->count == array_count(msg->windows)) return false;
        msg->windows[msg->count++] = column->window_id;
    }
    return msg->count > 0;
}

static void scroll_view_flush(struct view *view)
{
    int count = scroll_column_count(view);
    bool animate = g_window_manager.window_animation_duration != 0;
    struct window_capture *window_list = NULL;

    struct scroll_border_message borders = {0};
    mach_port_t port = MACH_PORT_NULL;
    bool notified = !animate && g_bs_port && scroll_view_border_message(view, &borders) &&
                    bootstrap_look_up(g_bs_port, "git.felix.jbevent", &port) == KERN_SUCCESS &&
                    mach_send(port, &borders, sizeof(borders), MACH_SEND_TIMEOUT);

    if (!animate && count > 1) SLSDisableUpdate(g_connection);
    for (int i = 0; i < count; ++i) {
        int index = scroll_view_flush_index(view, i);
        struct scroll_column *column = &view->scroll.column_list[index];
        struct window *window = window_manager_find_window(&g_window_manager, column->window_id);
        if (!window) continue;

        struct area area = view_scroll_column_area(view, index);
        if (animate) {
            ts_buf_push(window_list, ((struct window_capture) { window, area.x, area.y, area.w, area.h }));
        } else {
            scroll_view_apply_area(window, area);
        }
    }
    if (notified) {
        borders.event = 0x53435232; // SCR2
        mach_send(port, &borders, sizeof(borders), MACH_SEND_TIMEOUT);
    }
    if (port) mach_port_deallocate(mach_task_self(), port);
    if (!animate && count > 1) SLSReenableUpdate(g_connection);
    if (window_list) window_manager_animate_window_list(window_list, ts_buf_len(window_list));
    view->scroll.flushed_viewport_x = view->scroll.viewport_x;
    view->scroll.focus_changed = false;
}

static void area_make_pair(enum window_node_split split, int gap, float ratio, struct area *parent_area, struct area *left_area, struct area *right_area)
{
    if (split == SPLIT_Y) {
        *left_area  = *parent_area;
        *right_area = *parent_area;

        float left_width  = (parent_area->w - gap) * ratio;
        float right_width = (parent_area->w - gap) * (1 - ratio);

        left_area->w   = (int)left_width;
        right_area->w  = (int)right_width;
        right_area->x += (int)(left_width + 0.5f) + gap;
    } else {
        *left_area  = *parent_area;
        *right_area = *parent_area;

        float left_width  = (parent_area->h - gap) * ratio;
        float right_width = (parent_area->h - gap) * (1 - ratio);

        left_area->h   = (int)left_width;
        right_area->h  = (int)right_width;
        right_area->y += (int)(left_width + 0.5f) + gap;
    }
}

static void area_make_pair_for_node(struct view *view, struct window_node *node)
{
    enum window_node_split split = window_node_get_split(view, node);
    float ratio = window_node_get_ratio(node);
    int gap     = window_node_get_gap(view);

    area_make_pair(split, gap, ratio, &node->area, &node->left->area, &node->right->area);

    node->split = split;
    node->ratio = ratio;
}

static inline bool window_node_is_occupied(struct window_node *node)
{
    return node->window_count != 0;
}

static inline bool window_node_is_intermediate(struct window_node *node)
{
    return node->parent != NULL;
}

static inline bool window_node_is_leaf(struct window_node *node)
{
    return node->left == NULL && node->right == NULL;
}

static inline bool window_node_is_left_child(struct window_node *node)
{
    return node->parent && node->parent->left == node;
}

static inline bool window_node_is_right_child(struct window_node *node)
{
    return node->parent && node->parent->right == node;
}

static void window_node_equalize(struct window_node *node, uint32_t axis_flag)
{
    if (node->left)  window_node_equalize(node->left, axis_flag);
    if (node->right) window_node_equalize(node->right, axis_flag);

    if ((axis_flag & SPLIT_Y) && node->split == SPLIT_Y) {
        node->ratio = g_space_manager.split_ratio;
    }

    if ((axis_flag & SPLIT_X) && node->split == SPLIT_X) {
        node->ratio = g_space_manager.split_ratio;
    }
}

static inline struct balance_node balance_node_add(struct balance_node a, struct balance_node b)
{
    return (struct balance_node) { a.y_count + b.y_count, a.x_count + b.x_count, };
}

static struct balance_node window_node_balance(struct window_node *node, uint32_t axis_flag)
{
    if (window_node_is_leaf(node)) {
        return (struct balance_node) {
            node->parent ? node->parent->split == SPLIT_Y : 0,
            node->parent ? node->parent->split == SPLIT_X : 0
        };
    }

    struct balance_node left_leafs  = window_node_balance(node->left, axis_flag);
    struct balance_node right_leafs = window_node_balance(node->right, axis_flag);
    struct balance_node total_leafs = balance_node_add(left_leafs, right_leafs);

    if (axis_flag & SPLIT_Y) {
        if (node->split == SPLIT_Y) {
            node->ratio = (float) left_leafs.y_count / total_leafs.y_count;
            --total_leafs.y_count;
        }
    }

    if (axis_flag & SPLIT_X) {
        if (node->split == SPLIT_X) {
            node->ratio = (float) left_leafs.x_count / total_leafs.x_count;
            --total_leafs.x_count;
        }
    }

    if (node->parent) {
        total_leafs.y_count += node->parent->split == SPLIT_Y;
        total_leafs.x_count += node->parent->split == SPLIT_X;
    }

    return total_leafs;
}

static void window_node_split(struct view *view, struct window_node *node, struct window *window)
{
    struct window_node *left = malloc(sizeof(struct window_node));
    memset(left, 0, sizeof(struct window_node));

    struct window_node *right = malloc(sizeof(struct window_node));
    memset(right, 0, sizeof(struct window_node));

    struct window_node *zoom = !g_space_manager.window_zoom_persist
                             ? NULL
                             : !node->zoom
                             ? NULL
                             : node->zoom == node->parent
                             ? node
                             : view->root;

    if (window_node_get_child(node) == CHILD_SECOND) {
        memcpy(left->window_list, node->window_list, sizeof(uint32_t) * node->window_count);
        memcpy(left->window_order, node->window_order, sizeof(uint32_t) * node->window_count);
        left->window_count = node->window_count;
        left->zoom = zoom;

        right->window_list[0] = window->id;
        right->window_order[0] = window->id;
        right->window_count = 1;
    } else {
        memcpy(right->window_list, node->window_list, sizeof(uint32_t) * node->window_count);
        memcpy(right->window_order, node->window_order, sizeof(uint32_t) * node->window_count);
        right->window_count = node->window_count;
        right->zoom = zoom;

        left->window_list[0] = window->id;
        left->window_order[0] = window->id;
        left->window_count = 1;
    }

    left->parent  = node;
    right->parent = node;

    node->window_count = 0;
    node->left  = left;
    node->right = right;
    node->zoom  = NULL;

    area_make_pair_for_node(view, node);
}

void window_node_update(struct view *view, struct window_node *node)
{
    if (window_node_is_leaf(node)) {
        if (node->insert_dir) insert_feedback_show(node);
    } else {
        area_make_pair_for_node(view, node);
        window_node_update(view, node->left);
        window_node_update(view, node->right);
    }
}

static void window_node_destroy(struct window_node *node)
{
    if (node->left)  window_node_destroy(node->left);
    if (node->right) window_node_destroy(node->right);

    for (int i = 0; i < node->window_count; ++i) {
        window_manager_remove_managed_window(&g_window_manager, node->window_list[i]);
    }

    insert_feedback_destroy(node);
    free(node);
}

static void window_node_clear_zoom(struct window_node *node)
{
    node->zoom = NULL;

    if (!window_node_is_leaf(node)) {
        window_node_clear_zoom(node->left);
        window_node_clear_zoom(node->right);
    }
}

void window_node_capture_windows(struct window_node *node, struct window_capture **window_list)
{
    if (window_node_is_leaf(node)) {
        for (int i = 0; i < node->window_count; ++i) {
            struct window *window = window_manager_find_window(&g_window_manager, node->window_list[i]);
            if (window) {
                struct area area = node->zoom ? node->zoom->area : node->area;
                ts_buf_push(*window_list, ((struct window_capture) { .window = window, .x = area.x, .y = area.y, .w = area.w, .h = area.h }));
            }
        }
    } else {
        window_node_capture_windows(node->left, window_list);
        window_node_capture_windows(node->right, window_list);
    }
}

void window_node_flush(struct window_node *node)
{
    struct window_capture *window_list = NULL;
    window_node_capture_windows(node, &window_list);
    if (window_list) window_manager_animate_window_list(window_list, ts_buf_len(window_list));
}

bool window_node_contains_window(struct window_node *node, uint32_t window_id)
{
    for (int i = 0; i < node->window_count; ++i) {
        if (node->window_list[i] == window_id) return true;
    }

    return false;
}

int window_node_index_of_window(struct window_node *node, uint32_t window_id)
{
    for (int i = 0; i < node->window_count; ++i) {
        if (node->window_list[i] == window_id) return i;
    }

    return 0;
}

void window_node_swap_window_list(struct window_node *a_node, struct window_node *b_node)
{
    uint32_t tmp_window_list[NODE_MAX_WINDOW_COUNT];
    uint32_t tmp_window_order[NODE_MAX_WINDOW_COUNT];
    uint32_t tmp_window_count;

    memcpy(tmp_window_list, a_node->window_list, sizeof(uint32_t) * a_node->window_count);
    memcpy(tmp_window_order, a_node->window_order, sizeof(uint32_t) * a_node->window_count);
    tmp_window_count = a_node->window_count;

    memcpy(a_node->window_list, b_node->window_list, sizeof(uint32_t) * b_node->window_count);
    memcpy(a_node->window_order, b_node->window_order, sizeof(uint32_t) * b_node->window_count);
    a_node->window_count = b_node->window_count;

    memcpy(b_node->window_list, tmp_window_list, sizeof(uint32_t) * tmp_window_count);
    memcpy(b_node->window_order, tmp_window_order, sizeof(uint32_t) * tmp_window_count);
    b_node->window_count = tmp_window_count;

    a_node->zoom = NULL;
    b_node->zoom = NULL;
}

struct window_node *window_node_find_first_leaf(struct window_node *root)
{
    struct window_node *node = root;
    while (!window_node_is_leaf(node)) {
        node = node->left;
    }
    return node;
}

struct window_node *window_node_find_last_leaf(struct window_node *root)
{
    struct window_node *node = root;
    while (!window_node_is_leaf(node)) {
        node = node->right;
    }
    return node;
}

struct window_node *window_node_find_prev_leaf(struct window_node *node)
{
    if (!node->parent) return NULL;

    if (window_node_is_left_child(node)) {
        return window_node_find_prev_leaf(node->parent);
    }

    if (window_node_is_leaf(node->parent->left)) {
        return node->parent->left;
    }

    return window_node_find_last_leaf(node->parent->left->right);
}

struct window_node *window_node_find_next_leaf(struct window_node *node)
{
    if (!node->parent) return NULL;

    if (window_node_is_right_child(node)) {
        return window_node_find_next_leaf(node->parent);
    }

    if (window_node_is_leaf(node->parent->right)) {
        return node->parent->right;
    }

    return window_node_find_first_leaf(node->parent->right->left);
}

void window_node_rotate(struct window_node *node, int degrees)
{
    if ((degrees ==  90 && node->split == SPLIT_Y) ||
        (degrees == 270 && node->split == SPLIT_X) ||
        (degrees == 180)) {
        struct window_node *temp = node->left;
        node->left  = node->right;
        node->right = temp;
        node->ratio = 1 - node->ratio;
    }

    if (degrees != 180) {
        if (node->split == SPLIT_X) {
            node->split = SPLIT_Y;
        } else if (node->split == SPLIT_Y) {
            node->split = SPLIT_X;
        }
    }

    if (!window_node_is_leaf(node)) {
        window_node_rotate(node->left, degrees);
        window_node_rotate(node->right, degrees);
    }
}

struct window_node *window_node_mirror(struct window_node *node, enum window_node_split axis)
{
    if (!window_node_is_leaf(node)) {
        struct window_node *left = window_node_mirror(node->left, axis);
        struct window_node *right = window_node_mirror(node->right, axis);

        if (node->split == axis) {
            node->left = right;
            node->right = left;
        }
    }

    return node;
}

struct window_node *window_node_fence(struct window_node *node, int dir)
{
    if (!node) return NULL;

    for (struct window_node *parent = node->parent; parent; parent = parent->parent) {
        if ((dir == DIR_NORTH && parent->split == SPLIT_X && parent->area.y < node->area.y) ||
            (dir == DIR_WEST  && parent->split == SPLIT_Y && parent->area.x < node->area.x) ||
            (dir == DIR_SOUTH && parent->split == SPLIT_X && (parent->area.y + parent->area.h) > (node->area.y + node->area.h)) ||
            (dir == DIR_EAST  && parent->split == SPLIT_Y && (parent->area.x + parent->area.w) > (node->area.x + node->area.w))) {
                return parent;
        }
    }

    return NULL;
}

struct window_node *view_find_min_depth_leaf_node(struct window_node *node)
{
    struct window_node *list[256] = { node };

    for (int i = 0, j = 0; i < 256; ++i) {
        if (window_node_is_leaf(list[i])) {
            return list[i];
        }

        list[++j] = list[i]->left;
        list[++j] = list[i]->right;
    }

    return NULL;
}

static inline bool area_is_in_direction(struct area *r1, CGPoint r1_max, struct area *r2, CGPoint r2_max, int direction)
{
    if (direction == DIR_NORTH && r1_max.y <= r2->y) return false;
    if (direction == DIR_EAST  && r2_max.x <= r1->x) return false;
    if (direction == DIR_SOUTH && r2_max.y <= r1->y) return false;
    if (direction == DIR_WEST  && r1_max.x <= r2->x) return false;

    if (direction == DIR_NORTH || direction == DIR_SOUTH) {
        return ((r2_max.x >  r1->x && r2_max.x <= r1_max.x) ||
                (r2->x    <  r1->x && r2_max.x >  r1_max.x) ||
                (r2->x    >= r1->x && r2->x    <  r1_max.x));
    }

    if (direction == DIR_EAST || direction == DIR_WEST) {
        return ((r2_max.y >  r1->y && r2_max.y <= r1_max.y) ||
                (r2->y    <  r1->y && r2_max.y >  r1_max.y) ||
                (r2->y    >= r1->y && r2->y    <  r1_max.y));
    }

    return false;
}

static inline int area_distance_in_direction(struct area *r1, CGPoint r1_max, struct area *r2, CGPoint r2_max, int direction)
{
    switch (direction) {
    case DIR_NORTH: {
        return r2_max.y > r1->y ? r2_max.y - r1->y : r1->y - r2_max.y;
    } break;
    case DIR_EAST: {
        return r2->x < r1_max.x ? r1_max.x - r2->x : r2->x - r1_max.x;
    } break;
    case DIR_SOUTH: {
        return r2->y < r1_max.y ? r1_max.y - r2->y : r2->y - r1_max.y;
    } break;
    case DIR_WEST: {
        return r2_max.x > r1->x ? r2_max.x - r1->x : r1->x - r2_max.x;
    } break;
    }

    return INT_MAX;
}

struct window_node *view_find_window_node_in_direction(struct view *view, struct window_node *source, int direction)
{
    int window_count;
    uint32_t *window_list = space_window_list(view->sid, &window_count, false);
    if (!window_list) return NULL;

    int best_distance = INT_MAX;
    int best_rank = INT_MAX;
    struct window_node *best_node = NULL;
    CGPoint source_area_max = area_max_point(source->area);

    for (struct window_node *target = window_node_find_first_leaf(view->root); target; target = window_node_find_next_leaf(target)) {
        if (source == target) continue;

        CGPoint target_area_max = area_max_point(target->area);
        if (area_is_in_direction(&source->area, source_area_max, &target->area, target_area_max, direction)) {
            int distance = area_distance_in_direction(&source->area, source_area_max, &target->area, target_area_max, direction);
            int rank = window_manager_find_rank_of_window_in_list(target->window_order[0], window_list, window_count);
            if ((distance < best_distance) || (distance == best_distance && rank < best_rank)) {
                best_node = target;
                best_distance = distance;
                best_rank = rank;
            }
        }
    }

    return best_node;
}

struct window_node *view_find_window_node(struct view *view, uint32_t window_id)
{
    if (view_is_scroll_layout(view)) return NULL;

    for (struct window_node *node = window_node_find_first_leaf(view->root); node; node = window_node_find_next_leaf(node)) {
        if (window_node_contains_window(node, window_id)) return node;
    }

    return NULL;
}

struct window_node *view_remove_window_node(struct view *view, struct window *window)
{
    if (view_is_scroll_layout(view)) {
        int index = scroll_view_find_column_index(view, window->id);
        if (index == -1) return NULL;

        int count = scroll_column_count(view);
        if (index < count - 1) {
            memmove(view->scroll.column_list + index,
                    view->scroll.column_list + index + 1,
                    sizeof(struct scroll_column) * (count - index - 1));
        }
        buf__hdr(view->scroll.column_list)->len--;

        view->scroll.focused_index = scroll_view_focus_index_after_removal(count, index, view->scroll.focused_index);

        if (view->insertion_point == window->id) {
            view->insertion_point = view->scroll.focused_index >= 0 ? view->scroll.column_list[view->scroll.focused_index].window_id : 0;
        }

        scroll_view_update(view);
        return NULL;
    }

    struct window_node *node = view_find_window_node(view, window->id);
    if (!node) return NULL;

    if (node->window_count > 1) {
        bool removed_entry = false;
        bool removed_order = false;

        for (int i = 0; i < node->window_count; ++i) {
            if (!removed_entry && node->window_list[i] == window->id) {
                memmove(node->window_list + i, node->window_list + i + 1, sizeof(uint32_t) * (node->window_count - i - 1));
                removed_entry = true;
            }

            if (!removed_order && node->window_order[i] == window->id) {
                memmove(node->window_order + i, node->window_order + i + 1, sizeof(uint32_t) * (node->window_count - i - 1));
                removed_order = true;
            }
        }

        assert(removed_entry);
        assert(removed_order);
        --node->window_count;

        if (view->insertion_point == window->id) {
            view->insertion_point = node->window_order[0];
        }

        return NULL;
    }

    if (node == view->root) {
        view->insertion_point = 0;
        insert_feedback_destroy(node);
        memset(node, 0, sizeof(struct window_node));
        view_update(view);
        return NULL;
    }

    struct window_node *parent = node->parent;
    struct window_node *child  = window_node_is_right_child(node)
                               ? parent->left
                               : parent->right;


    memcpy(parent->window_list, child->window_list, sizeof(uint32_t) * child->window_count);
    memcpy(parent->window_order, child->window_order, sizeof(uint32_t) * child->window_count);
    parent->window_count = child->window_count;

    parent->left      = NULL;
    parent->right     = NULL;
    parent->zoom      = !g_space_manager.window_zoom_persist
                      ? NULL
                      : !child->zoom
                      ? NULL
                      : child->zoom == parent
                      ? parent->parent
                      : view->root;

    if (child->insert_dir) {
        parent->feedback_window = child->feedback_window;
        parent->insert_dir      = child->insert_dir;
        parent->split           = child->split;
        parent->child           = child->child;
        insert_feedback_show(parent);
    }

    if (window_node_is_intermediate(child) && !window_node_is_leaf(child)) {
        parent->left          = child->left;
        parent->left->parent  = parent;
        parent->left->zoom    = !g_space_manager.window_zoom_persist
                              ? NULL
                              : !child->left->zoom
                              ? NULL
                              : child->left->zoom == child
                              ? parent
                              : view->root;

        parent->right         = child->right;
        parent->right->parent = parent;
        parent->right->zoom   = !g_space_manager.window_zoom_persist
                              ? NULL
                              : !child->right->zoom
                              ? NULL
                              : child->right->zoom == child
                              ? parent
                              : view->root;

        if (!g_space_manager.window_zoom_persist) {
            window_node_clear_zoom(parent);
        }

        window_node_update(view, parent);
    }

    insert_feedback_destroy(node);
    free(child);
    free(node);

    if (view->auto_balance != SPLIT_NONE) {
        window_node_balance(view->root, view->auto_balance);
        view_update(view);
        return view->root;
    }

    return parent;
}

void view_stack_window_node(struct window_node *node, struct window *window)
{
    int insert_index = node->window_count;

    for (int i = 0; i < node->window_count; ++i) {
        if (node->window_list[i] == node->window_order[0]) {
            insert_index = i+1;
            break;
        }
    }

    if (insert_index < node->window_count) {
        memmove(node->window_list + insert_index + 1, node->window_list + insert_index, sizeof(uint32_t) * (node->window_count - insert_index));
    }

    node->window_list[insert_index] = window->id;
    memmove(node->window_order + 1, node->window_order, sizeof(uint32_t) * node->window_count);
    node->window_order[0] = window->id;
    ++node->window_count;
}

static void view_order_window_after_insert(struct view *view, struct window *window)
{
    if (view->layout != VIEW_BSP && view->layout != VIEW_STACK) return;

    struct window_node *node = view_find_window_node(view, window->id);
    if (!node) return;

    if (node->window_count > 1) {
        if (node->window_order[0] == window->id) {
            if (!scripting_addition_order_window(window->id, 1, node->window_order[1])) {
                daemon_fail(stderr, "scripting-addition order rejected for window %u during stack insert.\n", window->id);
            }
        }

        return;
    }

    if (view->layout != VIEW_BSP || !node->parent) return;

    struct window_node *sibling = window_node_is_left_child(node)
                                ? node->parent->right
                                : node->parent->left;
    if (!sibling || !window_node_is_leaf(sibling) || !sibling->window_count) return;

    if (!scripting_addition_order_window(window->id, 1, sibling->window_order[0])) {
        daemon_fail(stderr, "scripting-addition order rejected for window %u during bsp insert.\n", window->id);
    }
}

struct window_node *view_add_window_node_with_insertion_point(struct view *view, struct window *window, uint32_t insertion_point)
{
    if (view_is_scroll_layout(view)) {
        struct scroll_column column = {
            .window_id = window->id,
            .width = max(1.0f, floorf(view->scroll.area.w * g_space_manager.split_ratio)),
        };

        int insert_index = scroll_column_count(view);
        if (insertion_point) {
            int index = scroll_view_find_column_index(view, insertion_point);
            if (index != -1) insert_index = index + 1;
        } else if (g_space_manager.window_insertion_point == INSERT_FIRST) {
            insert_index = 0;
        } else if (g_space_manager.window_insertion_point == INSERT_FOCUSED && view->scroll.focused_index >= 0) {
            insert_index = view->scroll.focused_index + 1;
        }

        int column_count = scroll_column_count(view);
        int focused_index = view->scroll.focused_index;
        bool focus_inserted_window = window->id == g_window_manager.focused_window_id ||
                                     (!insertion_point && g_space_manager.window_insertion_point == INSERT_FOCUSED);

        buf__fit(view->scroll.column_list, 1);
        if (insert_index < column_count) {
            memmove(view->scroll.column_list + insert_index + 1,
                    view->scroll.column_list + insert_index,
                    sizeof(struct scroll_column) * (column_count - insert_index));
        }

        view->scroll.column_list[insert_index] = column;
        buf__hdr(view->scroll.column_list)->len++;

        if (focus_inserted_window) {
            view->scroll.focused_index = insert_index;
        } else if (in_range_ie(focused_index, 0, column_count) && insert_index <= focused_index) {
            view->scroll.focused_index = focused_index + 1;
        }

        scroll_view_update(view);
        view->insertion_point = window->id;
        return NULL;
    }

    if (!window_node_is_occupied(view->root) &&
        window_node_is_leaf(view->root)) {
        view->root->window_list[0] = window->id;
        view->root->window_order[0] = window->id;
        view->root->window_count = 1;
        return view->root;
    } else if (view->layout == VIEW_BSP) {
        uint32_t prev_insertion_point = 0;
        struct window_node *leaf = NULL;

        if (insertion_point) {
            prev_insertion_point = view->insertion_point;
            view->insertion_point = insertion_point;
        }

        if (view->insertion_point) {
            leaf = view_find_window_node(view, view->insertion_point);
            view->insertion_point = prev_insertion_point;

            if (leaf) {
                bool do_stack = leaf->insert_dir == STACK;

                leaf->insert_dir = 0;
                insert_feedback_destroy(leaf);

                if (do_stack) {
                    view_stack_window_node(leaf, window);
                    view_order_window_after_insert(view, window);
                    return leaf;
                }
            }
        }

        if (!leaf) {
            if (g_space_manager.window_insertion_point == INSERT_FOCUSED) {
                leaf = view_find_window_node(view, g_window_manager.focused_window_id);
            } else if (g_space_manager.window_insertion_point == INSERT_FIRST) {
                leaf = window_node_find_first_leaf(view->root);
            } else if (g_space_manager.window_insertion_point == INSERT_LAST) {
                leaf = window_node_find_last_leaf(view->root);
            }

            if (!leaf) leaf = view_find_min_depth_leaf_node(view->root);
        }

        window_node_split(view, leaf, window);
        view_order_window_after_insert(view, window);

        if (view->auto_balance != SPLIT_NONE) {
            window_node_balance(view->root, view->auto_balance);
            view_update(view);
            return view->root;
        }

        return leaf;
    } else if (view->layout == VIEW_STACK) {
        view_stack_window_node(view->root, window);
        view_order_window_after_insert(view, window);
        return view->root;
    }

    return NULL;
}

struct window_node *view_add_window_node(struct view *view, struct window *window)
{
    return view_add_window_node_with_insertion_point(view, window, 0);
}

uint32_t *view_find_window_list(struct view *view, int *window_count)
{
    *window_count = 0;

    if (view_is_scroll_layout(view)) {
        int count = scroll_column_count(view);
        if (!count) return NULL;

        uint32_t *window_list = ts_alloc_list(uint32_t, count);
        for (int i = 0; i < count; ++i) {
            window_list[(*window_count)++] = view->scroll.column_list[i].window_id;
        }

        return window_list;
    }

    int capacity = 13;
    uint32_t *window_list = ts_alloc_list(uint32_t, capacity);

    for (struct window_node *node = window_node_find_first_leaf(view->root); node; node = window_node_find_next_leaf(node)) {
        if (*window_count + node->window_count >= capacity) {
            ts_expand(window_list, sizeof(uint32_t) * capacity, sizeof(uint32_t) * capacity);
            capacity *= 2;
        }

        for (int i = 0; i < node->window_count; ++i) {
            window_list[(*window_count)++] = node->window_list[i];
        }
    }

    return window_list;
}

int view_find_window_index(struct view *view, uint32_t window_id)
{
    if (view_is_scroll_layout(view)) {
        return scroll_view_find_column_index(view, window_id);
    }

    int index = 0;
    for (struct window_node *node = window_node_find_first_leaf(view->root); node; node = window_node_find_next_leaf(node)) {
        for (int i = 0; i < node->window_count; ++i, ++index) {
            if (node->window_list[i] == window_id) return index;
        }
    }

    return -1;
}

uint32_t view_find_prev_window_id(struct view *view, uint32_t window_id)
{
    if (view_is_scroll_layout(view)) {
        int index = scroll_view_find_column_index(view, window_id);
        return index > 0 ? view->scroll.column_list[index - 1].window_id : 0;
    }

    struct window_node *node = view_find_window_node(view, window_id);
    struct window_node *prev = node ? window_node_find_prev_leaf(node) : NULL;
    return prev ? prev->window_order[0] : 0;
}

uint32_t view_find_next_window_id(struct view *view, uint32_t window_id)
{
    if (view_is_scroll_layout(view)) {
        int index = scroll_view_find_column_index(view, window_id);
        return index != -1 && in_range_ie(index + 1, 0, scroll_column_count(view)) ? view->scroll.column_list[index + 1].window_id : 0;
    }

    struct window_node *node = view_find_window_node(view, window_id);
    struct window_node *next = node ? window_node_find_next_leaf(node) : NULL;
    return next ? next->window_order[0] : 0;
}

uint32_t view_find_first_window_id(struct view *view)
{
    if (view_is_scroll_layout(view)) {
        return scroll_column_count(view) ? view->scroll.column_list[0].window_id : 0;
    }

    struct window_node *first = window_node_find_first_leaf(view->root);
    return first ? first->window_order[0] : 0;
}

uint32_t view_find_last_window_id(struct view *view)
{
    if (view_is_scroll_layout(view)) {
        int count = scroll_column_count(view);
        return count ? view->scroll.column_list[count - 1].window_id : 0;
    }

    struct window_node *last = window_node_find_last_leaf(view->root);
    return last ? last->window_order[0] : 0;
}

bool view_swap_window_order(struct view *view, uint32_t a_id, uint32_t b_id)
{
    if (!view_is_scroll_layout(view)) return false;

    int a_index = scroll_view_find_column_index(view, a_id);
    int b_index = scroll_view_find_column_index(view, b_id);
    if (a_index == -1 || b_index == -1) return false;

    struct scroll_column tmp = view->scroll.column_list[a_index];
    view->scroll.column_list[a_index] = view->scroll.column_list[b_index];
    view->scroll.column_list[b_index] = tmp;

    if (view->scroll.focused_index == a_index) {
        view->scroll.focused_index = b_index;
    } else if (view->scroll.focused_index == b_index) {
        view->scroll.focused_index = a_index;
    }

    scroll_view_update(view);
    return true;
}

bool view_warp_window_order(struct view *view, uint32_t a_id, uint32_t b_id)
{
    if (!view_is_scroll_layout(view)) return false;

    int a_index = scroll_view_find_column_index(view, a_id);
    int b_index = scroll_view_find_column_index(view, b_id);
    if (a_index == -1 || b_index == -1 || a_index == b_index) return false;

    int old_focus = view->scroll.focused_index;
    bool moving_focused_column = a_index == old_focus;
    bool move_after_target = a_index < b_index;
    struct scroll_column column = view->scroll.column_list[a_index];
    if (a_index < scroll_column_count(view) - 1) {
        memmove(view->scroll.column_list + a_index,
                view->scroll.column_list + a_index + 1,
                sizeof(struct scroll_column) * (scroll_column_count(view) - a_index - 1));
    }
    buf__hdr(view->scroll.column_list)->len--;
    if (a_index < old_focus) --old_focus;

    if (a_index < b_index) --b_index;
    int insert_index = move_after_target ? b_index + 1 : b_index;

    buf__fit(view->scroll.column_list, 1);
    if (insert_index < scroll_column_count(view)) {
        memmove(view->scroll.column_list + insert_index + 1,
                view->scroll.column_list + insert_index,
                sizeof(struct scroll_column) * (scroll_column_count(view) - insert_index));
    }
    view->scroll.column_list[insert_index] = column;
    buf__hdr(view->scroll.column_list)->len++;

    if (moving_focused_column) {
        view->scroll.focused_index = insert_index;
    } else {
        if (insert_index <= old_focus) ++old_focus;
        view->scroll.focused_index = old_focus;
    }

    scroll_view_update(view);
    return true;
}

bool view_resize_window(struct view *view, uint32_t window_id, int direction, float dx, float dy)
{
    if (!view_is_scroll_layout(view)) return false;
    if ((direction & (HANDLE_TOP|HANDLE_BOTTOM)) || direction == HANDLE_ABS) return false;
    (void) dy;

    int index = scroll_view_find_column_index(view, window_id);
    if (index == -1) return false;

    struct scroll_column *column = &view->scroll.column_list[index];
    float delta = (direction & HANDLE_LEFT) ? -dx : dx;
    column->width = max(1.0f, column->width + delta);
    scroll_view_update(view);
    return true;
}

static bool scroll_view_select_column(struct view *view, int index)
{
    int previous_index = view->scroll.focused_index;
    float previous_viewport_x = view->scroll.viewport_x;
    scroll_view_center_on_index(view, index);
    if (previous_index == view->scroll.focused_index &&
        previous_viewport_x == view->scroll.viewport_x) {
        return false;
    }

    view->scroll.focus_changed = true;
    view_set_flag(view, VIEW_IS_DIRTY);
    return true;
}

bool view_set_focused_window(struct view *view, uint32_t window_id)
{
    if (!view_is_scroll_layout(view)) return false;
    int index = scroll_view_find_column_index(view, window_id);
    return index != -1 && scroll_view_select_column(view, index);
}

uint32_t view_find_focus_successor(struct view *view, struct area removed_area)
{
    if (view_is_scroll_layout(view)) {
        if (!in_range_ie(view->scroll.focused_index, 0, scroll_column_count(view))) return 0;
        return view->scroll.column_list[view->scroll.focused_index].window_id;
    }

    if (!view->root) return 0;

    float cx = removed_area.x + removed_area.w * 0.5f;
    float cy = removed_area.y + removed_area.h * 0.5f;

    struct window_node *fallback = NULL;
    for (struct window_node *node = window_node_find_first_leaf(view->root); node; node = window_node_find_next_leaf(node)) {
        if (!node->window_count) continue;
        if (!fallback) fallback = node;

        if (cx >= node->area.x && cx < node->area.x + node->area.w &&
            cy >= node->area.y && cy < node->area.y + node->area.h) {
            return node->window_order[0];
        }
    }

    return fallback ? fallback->window_order[0] : 0;
}

bool view_scroll_step(struct view *view, int direction)
{
    if (!view_is_scroll_layout(view)) return false;
    if (!scroll_column_count(view)) return false;
    if (direction != DIR_EAST && direction != DIR_WEST) return false;

    int index = view->scroll.focused_index;
    if (!in_range_ie(index, 0, scroll_column_count(view))) index = 0;
    if (direction == DIR_EAST) ++index;
    if (direction == DIR_WEST) --index;
    if (!in_range_ie(index, 0, scroll_column_count(view))) return false;

    return scroll_view_select_column(view, index);
}

bool view_is_invalid(struct view *view)
{
    return !view_check_flag(view, VIEW_IS_VALID);
}

bool view_is_dirty(struct view *view)
{
    return view_check_flag(view, VIEW_IS_DIRTY);
}

void view_flush(struct view *view)
{
    if (space_is_visible(view->sid)) {
        if (view_is_scroll_layout(view)) {
            scroll_view_flush(view);
        } else {
            window_node_flush(view->root);
        }
        view_clear_flag(view, VIEW_IS_DIRTY);
    } else {
        view_set_flag(view, VIEW_IS_DIRTY);
    }
}

void view_serialize(FILE *rsp, struct view *view, uint64_t flags)
{
    TIME_FUNCTION;

    if (flags == 0x0) flags |= ~flags;

    bool did_output = false;
    fprintf(rsp, "{\n");

    if (flags & SPACE_PROPERTY_ID) {
        fprintf(rsp, "\t\"id\":%lld", view->sid);
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_UUID) {
        if (did_output) fprintf(rsp, ",\n");

        char *uuid = ts_cfstring_copy(view->uuid);
        fprintf(rsp, "\t\"uuid\":\"%s\"", uuid ? uuid : "<unknown>");
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_INDEX) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"index\":%d", space_manager_mission_control_index(view->sid));
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_LABEL) {
        if (did_output) fprintf(rsp, ",\n");

        struct space_label *space_label = space_manager_get_label_for_space(&g_space_manager, view->sid);
        fprintf(rsp, "\t\"label\":\"%s\"", space_label ? space_label->label : "");
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_TYPE) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"type\":\"%s\"", view_type_str[view->layout]);
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_DISPLAY) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"display\":%d", display_manager_display_id_arrangement(space_display_id(view->sid)));
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_WINDOWS) {
        if (did_output) fprintf(rsp, ",\n");

        int window_count = 0;
        uint32_t *window_list = space_window_list(view->sid, &window_count, true);

        fprintf(rsp, "\t\"windows\":[");
        for (int i = 0; i < window_count; ++i) {
            if (i < window_count - 1) {
                fprintf(rsp, "%d, ", window_list[i]);
            } else {
                fprintf(rsp, "%d", window_list[i]);
            }
        }
        fprintf(rsp, "]");
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_FIRST_WINDOW) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"first-window\":%d", view_find_first_window_id(view));
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_LAST_WINDOW) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"last-window\":%d", view_find_last_window_id(view));
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_HAS_FOCUS) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"has-focus\":%s", json_bool(view->sid == g_space_manager.current_space_id));
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_IS_VISIBLE) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"is-visible\":%s", json_bool(space_is_visible(view->sid)));
        did_output = true;
    }

    if (flags & SPACE_PROPERTY_IS_FULLSCREEN) {
        if (did_output) fprintf(rsp, ",\n");

        fprintf(rsp, "\t\"is-native-fullscreen\":%s", json_bool(space_is_fullscreen(view->sid)));
    }

    fprintf(rsp, "\n}");
}

void view_update(struct view *view)
{
    if (view_is_scroll_layout(view)) {
        scroll_view_update(view);
        return;
    }

    uint32_t did = space_display_id(view->sid);
    CGRect frame = display_bounds_constrained(did, false);
    view->root->area = area_from_cgrect(frame);

    if (view_check_flag(view, VIEW_ENABLE_PADDING)) {
        view->root->area.x += view->left_padding;
        view->root->area.w -= (view->left_padding + view->right_padding);
        view->root->area.y += view->top_padding;
        view->root->area.h -= (view->top_padding + view->bottom_padding);
    }

    window_node_update(view, view->root);
    view_set_flag(view, VIEW_IS_VALID);
    view_set_flag(view, VIEW_IS_DIRTY);
}

struct view *view_create(uint64_t sid)
{
    struct view *view = malloc(sizeof(struct view));
    if (!view) return NULL;

    memset(view, 0, sizeof(struct view));

    view->root = malloc(sizeof(struct window_node));
    if (!view->root) {
        free(view);
        return NULL;
    }

    memset(view->root, 0, sizeof(struct window_node));

    view->sid = sid;
    view->uuid = SLSSpaceCopyName(g_connection, sid);
    view->scroll.focused_index = -1;

    view_set_flag(view, VIEW_ENABLE_PADDING);
    view_set_flag(view, VIEW_ENABLE_GAP);

    if (space_is_user(view->sid)) {
        if (!view_check_flag(view, VIEW_LAYOUT))         view->layout         = g_space_manager.layout;
        if (!view_check_flag(view, VIEW_TOP_PADDING))    view->top_padding    = g_space_manager.top_padding;
        if (!view_check_flag(view, VIEW_BOTTOM_PADDING)) view->bottom_padding = g_space_manager.bottom_padding;
        if (!view_check_flag(view, VIEW_LEFT_PADDING))   view->left_padding   = g_space_manager.left_padding;
        if (!view_check_flag(view, VIEW_RIGHT_PADDING))  view->right_padding  = g_space_manager.right_padding;
        if (!view_check_flag(view, VIEW_WINDOW_GAP))     view->window_gap     = g_space_manager.window_gap;
        if (!view_check_flag(view, VIEW_AUTO_BALANCE))   view->auto_balance   = g_space_manager.auto_balance;
        if (!view_check_flag(view, VIEW_SPLIT_TYPE))     view->split_type     = g_space_manager.split_type;
        view_update(view);
    } else {
        view->layout = VIEW_FLOAT;
    }

    return view;
}

void view_clear(struct view *view)
{
    if (view->scroll.column_list) {
        for (int i = 0; i < scroll_column_count(view); ++i) {
            window_manager_remove_managed_window(&g_window_manager, view->scroll.column_list[i].window_id);
        }
        buf_free(view->scroll.column_list);
        view->scroll.column_list = NULL;
        view->scroll.focused_index = -1;
    }

    if (view->root) {
        if (view->root->left)  window_node_destroy(view->root->left);
        if (view->root->right) window_node_destroy(view->root->right);

        for (int i = 0; i < view->root->window_count; ++i) {
            window_manager_remove_managed_window(&g_window_manager, view->root->window_list[i]);
        }

        insert_feedback_destroy(view->root);
        memset(view->root, 0, sizeof(struct window_node));
        view_update(view);
    }
}

void view_destroy(struct view *view)
{
    if (view->scroll.column_list) {
        for (int i = 0; i < scroll_column_count(view); ++i) {
            window_manager_remove_managed_window(&g_window_manager, view->scroll.column_list[i].window_id);
        }
        buf_free(view->scroll.column_list);
        view->scroll.column_list = NULL;
    }

    if (view->root) {
        window_node_destroy(view->root);
    }

    if (view->uuid) {
        CFRelease(view->uuid);
    }
}
