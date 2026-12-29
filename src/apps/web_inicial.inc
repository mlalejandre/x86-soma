/* SOMA_1098_ENCAJE (incluido en web_css.c): "initial", "unset" e "inherit" en todas las propiedades. Antes solo las mas corrientes: con
 * justify-content: unset, left: initial o flex: unset se quedaba lo que hubiera dicho otra regla, y aspect-ratio: inherit no hacia nada.
 * ini_txt: el valor inicial, escrito como en una hoja; her_copia: lo mismo que el padre. */
static const char *ini_txt(int prop)
{
    static const struct { uint16_t p; const char *v; } T[] = {
#define I(P, V) { PR_##P, V },
        I(MARGIN_TOP, "0") I(MARGIN_RIGHT, "0") I(MARGIN_BOTTOM, "0") I(MARGIN_LEFT, "0") I(MARGIN_INLINE, "0") I(MARGIN_BLOCK, "0")
        I(PADDING_TOP, "0") I(PADDING_RIGHT, "0") I(PADDING_BOTTOM, "0") I(PADDING_LEFT, "0") I(PADDING_INLINE, "0") I(PADDING_BLOCK, "0")
        I(TOP, "auto") I(RIGHT, "auto") I(BOTTOM, "auto") I(LEFT, "auto") I(INSET, "auto") I(INSET_BLOCK_START, "auto") I(INSET_INLINE, "auto") I(INSET_BLOCK, "auto")
        I(BORDER_TOP, "medium none currentcolor") I(BORDER_RIGHT, "medium none currentcolor") I(BORDER_BOTTOM, "medium none currentcolor") I(BORDER_LEFT, "medium none currentcolor") I(BORDER_BLOCK, "medium none currentcolor") I(BORDER_INLINE, "medium none currentcolor")
        I(BORDER_WIDTH, "medium") I(BORDER_TOP_WIDTH, "medium") I(BORDER_RIGHT_WIDTH, "medium") I(BORDER_BOTTOM_WIDTH, "medium") I(BORDER_LEFT_WIDTH, "medium") I(BORDER_BLOCK_WIDTH, "medium") I(BORDER_INLINE_WIDTH, "medium")
        I(BORDER_STYLE, "none") I(BORDER_TOP_STYLE, "none") I(BORDER_RIGHT_STYLE, "none") I(BORDER_BOTTOM_STYLE, "none") I(BORDER_LEFT_STYLE, "none") I(BORDER_BLOCK_STYLE, "none") I(BORDER_INLINE_STYLE, "none")
        I(BORDER_COLOR, "currentcolor") I(BORDER_TOP_COLOR, "currentcolor") I(BORDER_RIGHT_COLOR, "currentcolor") I(BORDER_BOTTOM_COLOR, "currentcolor") I(BORDER_LEFT_COLOR, "currentcolor") I(BORDER_BLOCK_COLOR, "currentcolor") I(BORDER_INLINE_COLOR, "currentcolor")
        I(TOP_LEFT_RADIUS, "0") I(TOP_RIGHT_RADIUS, "0") I(BOTTOM_LEFT_RADIUS, "0") I(BOTTOM_RIGHT_RADIUS, "0")
        I(FLEX, "0 1 auto") I(FLEX_GROW, "0") I(FLEX_SHRINK, "1") I(FLEX_BASIS, "auto") I(FLEX_DIRECTION, "row") I(FLEX_WRAP, "nowrap") I(FLEX_FLOW, "row nowrap")
        I(JUSTIFY_CONTENT, "normal") I(ALIGN_ITEMS, "normal") I(ALIGN_SELF, "auto") I(ALIGN_CONTENT, "normal") I(JUSTIFY_ITEMS, "normal") I(JUSTIFY_SELF, "auto") I(PLACE_ITEMS, "normal") I(PLACE_CONTENT, "normal") I(PLACE_SELF, "auto")
        I(ORDER, "0") I(GAP, "normal") I(GRID_GAP, "normal") I(ROW_GAP, "normal") I(COLUMN_GAP, "normal")
        I(GRID_TEMPLATE_COLUMNS, "none") I(GRID_TEMPLATE_ROWS, "none") I(GRID_AUTO_COLUMNS, "auto") I(GRID_AUTO_ROWS, "auto") I(GRID_AUTO_FLOW, "row") I(GRID_TEMPLATE_AREAS, "none") I(GRID_TEMPLATE, "none") I(GRID, "none")
        I(GRID_COLUMN, "auto") I(GRID_ROW, "auto") I(GRID_COLUMN_START, "auto") I(GRID_COLUMN_END, "auto") I(GRID_ROW_START, "auto") I(GRID_ROW_END, "auto") I(GRID_AREA, "auto")
        I(ASPECT_RATIO, "auto") I(OBJECT_FIT, "fill") I(OBJECT_POSITION, "50% 50%") I(OVERFLOW_X, "visible") I(OVERFLOW_Y, "visible") I(TEXT_OVERFLOW, "clip") I(VERTICAL_ALIGN, "baseline") I(CLEAR, "none") I(LINE_CLAMP, "none")
        I(TEXT_ALIGN, "start") I(TEXT_INDENT, "0") I(WHITE_SPACE, "normal") I(LINE_HEIGHT, "normal") I(LETTER_SPACING, "normal") I(VISIBILITY, "visible") I(CURSOR, "auto") I(FONT_SIZE, "medium") I(POINTER_EVENTS, "auto") I(USER_SELECT, "auto")
        I(OVERFLOW_WRAP, "normal") I(WORD_WRAP, "normal") I(WORD_BREAK, "normal") I(LIST_STYLE, "disc outside") I(LIST_STYLE_TYPE, "disc") I(LIST_STYLE_POSITION, "outside") I(BORDER_COLLAPSE, "separate") I(BORDER_SPACING, "0")
        I(BACKGROUND_POSITION, "0% 0%") I(BACKGROUND_POSITION_X, "0%") I(BACKGROUND_POSITION_Y, "0%") I(BACKGROUND_SIZE, "auto") I(BACKGROUND_REPEAT, "repeat") I(BACKGROUND_ATTACHMENT, "scroll") I(BACKGROUND_ORIGIN, "padding-box") I(BACKGROUND_CLIP, "border-box")
        I(TRANSFORM, "none") I(TRANSLATE, "none") I(ROTATE, "none") I(SCALE, "none") I(TRANSFORM_ORIGIN, "50% 50%") I(BACKFACE, "visible") I(CLIP, "auto") I(CLIP_PATH, "none")
        I(COLUMN_COUNT, "auto") I(COLUMN_WIDTH, "auto") I(COLUMNS, "auto") I(COLUMN_FILL, "balance") I(COLUMN_RULE_STYLE, "none") I(BREAK_INSIDE, "auto") I(TABLE_LAYOUT_, "auto") I(RESIZE, "none") I(OUTLINE_WIDTH, "medium") I(OUTLINE_OFFSET, "0")
        I(ANIMATION, "none") I(ANIMATION_NAME, "none") I(CONTAINER_TYPE, "normal") I(CONTAINER_NAME, "none") I(SCROLLBAR_WIDTH, "auto") I(SCROLL_SNAP_TYPE, "none") I(SCROLL_SNAP_ALIGN, "none") I(SCROLL_BEHAVIOR, "auto")
#undef I
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (T[i].p == prop) return T[i].v;
    return 0;
}
/* lo que se hereda aunque nadie lo pida: en estas, unset es inherit */
static int se_hereda(int prop) { return prop == PR_OVERFLOW_WRAP || prop == PR_WORD_WRAP || prop == PR_BORDER_SPACING; }
static int her_copia(struct wstyle *st, const struct wstyle *par, int prop)
{
    static const struct { uint16_t p, d, n; } T[] = {
#define H(P, C) { PR_##P, (uint16_t)__builtin_offsetof(struct wstyle, C), (uint16_t)sizeof(((struct wstyle *)0)->C) },
#define H4(P, C) H(P##_TOP, C[0]) H(P##_RIGHT, C[1]) H(P##_BOTTOM, C[2]) H(P##_LEFT, C[3])
        H4(MARGIN, margin) H(MARGIN_INLINE, margin[1]) H(MARGIN_INLINE, margin[3]) H(MARGIN_BLOCK, margin[0]) H(MARGIN_BLOCK, margin[2])
        H4(PADDING, padding) H(PADDING_INLINE, padding[1]) H(PADDING_INLINE, padding[3]) H(PADDING_BLOCK, padding[0]) H(PADDING_BLOCK, padding[2])
        H(TOP, top) H(RIGHT, right) H(BOTTOM, bottom) H(LEFT, left) H(INSET, top) H(INSET, right) H(INSET, bottom) H(INSET, left) H(INSET_BLOCK_START, top) H(INSET_INLINE, left) H(INSET_INLINE, right) H(INSET_BLOCK, top) H(INSET_BLOCK, bottom)
        H4(BORDER, bw_e) H4(BORDER, border_w) H4(BORDER, border_style) H4(BORDER, border_color) H(BORDER, bw_e) H(BORDER, border_w) H(BORDER, border_style) H(BORDER, border_color) H(BORDER_STYLE, border_style) H(BORDER_STYLE, border_w)
#define HB(P, a, b) H(BORDER_##P##_WIDTH, bw_e[a]) H(BORDER_##P##_WIDTH, bw_e[b]) H(BORDER_##P##_WIDTH, border_w[a]) H(BORDER_##P##_WIDTH, border_w[b]) H(BORDER_##P##_STYLE, border_style[a]) H(BORDER_##P##_STYLE, border_style[b]) H(BORDER_##P##_STYLE, border_w[a]) H(BORDER_##P##_STYLE, border_w[b]) \
        H(BORDER_##P, bw_e[a]) H(BORDER_##P, bw_e[b]) H(BORDER_##P, border_w[a]) H(BORDER_##P, border_w[b]) H(BORDER_##P, border_style[a]) H(BORDER_##P, border_style[b]) H(BORDER_##P, border_color[a]) H(BORDER_##P, border_color[b])
        HB(BLOCK, 0, 2) HB(INLINE, 3, 1)
        H(BORDER_BLOCK_COLOR, border_color[0]) H(BORDER_BLOCK_COLOR, border_color[2]) H(BORDER_INLINE_COLOR, border_color[1]) H(BORDER_INLINE_COLOR, border_color[3])
        H(BORDER_TOP_COLOR, border_color[0]) H(BORDER_RIGHT_COLOR, border_color[1]) H(BORDER_BOTTOM_COLOR, border_color[2]) H(BORDER_LEFT_COLOR, border_color[3]) H(BORDER_TOP_STYLE, border_style[0]) H(BORDER_TOP_STYLE, border_w[0])
        H(BORDER_RIGHT_STYLE, border_style[1]) H(BORDER_RIGHT_STYLE, border_w[1]) H(BORDER_BOTTOM_STYLE, border_style[2]) H(BORDER_BOTTOM_STYLE, border_w[2]) H(BORDER_LEFT_STYLE, border_style[3]) H(BORDER_LEFT_STYLE, border_w[3])
        H(TOP_LEFT_RADIUS, rad[0][0]) H(TOP_LEFT_RADIUS, rad[1][0]) H(TOP_LEFT_RADIUS, radius) H(TOP_RIGHT_RADIUS, rad[0][1]) H(TOP_RIGHT_RADIUS, rad[1][1]) H(TOP_RIGHT_RADIUS, radius)
        H(BOTTOM_RIGHT_RADIUS, rad[0][2]) H(BOTTOM_RIGHT_RADIUS, rad[1][2]) H(BOTTOM_RIGHT_RADIUS, radius) H(BOTTOM_LEFT_RADIUS, rad[0][3]) H(BOTTOM_LEFT_RADIUS, rad[1][3]) H(BOTTOM_LEFT_RADIUS, radius)
        H(FLEX, flex_grow) H(FLEX, flex_shrink) H(FLEX, flex_basis) H(FLEX_GROW, flex_grow) H(FLEX_SHRINK, flex_shrink) H(FLEX_BASIS, flex_basis) H(FLEX_DIRECTION, flex_dir) H(FLEX_WRAP, flex_wrap) H(FLEX_FLOW, flex_dir) H(FLEX_FLOW, flex_wrap)
        H(JUSTIFY_CONTENT, justify) H(JUSTIFY_CONTENT, jc_hay) H(ALIGN_ITEMS, align_items) H(ALIGN_SELF, align_self) H(ALIGN_CONTENT, align_content) H(ALIGN_CONTENT, ac_hay) H(JUSTIFY_ITEMS, justify_items) H(JUSTIFY_SELF, justify_self)
        H(PLACE_ITEMS, align_items) H(PLACE_ITEMS, justify_items) H(PLACE_CONTENT, align_content) H(PLACE_CONTENT, ac_hay) H(PLACE_CONTENT, justify) H(PLACE_CONTENT, jc_hay) H(PLACE_SELF, align_self) H(PLACE_SELF, justify_self)
        H(ORDER, order) H(GAP, gap_r) H(GAP, gap_c) H(GAP, gap_hay) H(GRID_GAP, gap_r) H(GRID_GAP, gap_c) H(GRID_GAP, gap_hay) H(ROW_GAP, gap_r) H(COLUMN_GAP, gap_c)
        H(GRID_TEMPLATE_COLUMNS, gts[0]) H(GRID_TEMPLATE_ROWS, gts[1]) H(GRID_AUTO_COLUMNS, gts[2]) H(GRID_AUTO_ROWS, gts[3]) H(GRID_AUTO_FLOW, grid_flow)
        H(GRID_COLUMN, gs[0]) H(GRID_COLUMN, ge[0]) H(GRID_COLUMN, gsp[0]) H(GRID_COLUMN, col_span) H(GRID_ROW, gs[1]) H(GRID_ROW, ge[1]) H(GRID_ROW, gsp[1]) H(GRID_AREA, garea) H(GRID_AREA, gs) H(GRID_AREA, ge) H(GRID_AREA, gsp) H(GRID_AREA, col_span)
        H(ASPECT_RATIO, ar_w) H(ASPECT_RATIO, ar_h) H(OBJECT_POSITION, obj_pos_x) H(OBJECT_POSITION, obj_pos_y) H(TEXT_OVERFLOW, text_overflow) H(FLOAT, floating) H(CLEAR, clear) H(LINE_CLAMP, line_clamp) H(BORDER_SPACING, spacing_h) H(BORDER_SPACING, spacing_v)
        H(BACKGROUND, bg_color) H(BACKGROUND, bg_image) H(BACKGROUND, has_grad) H(BACKGROUND, grad_dir) H(BACKGROUND, grad_a) H(BACKGROUND, grad_b) H(BACKGROUND, fo) H(BACKGROUND, bg_repeat) H(BACKGROUND, bg_size_mode) H(BACKGROUND, bg_w) H(BACKGROUND, bg_h)
        H(BACKGROUND, bg_pos_x) H(BACKGROUND, bg_pos_y) H(BACKGROUND, bg_off_x) H(BACKGROUND, bg_off_y) H(BACKGROUND_IMAGE, bg_image) H(BACKGROUND_IMAGE, has_grad) H(BACKGROUND_IMAGE, grad_dir) H(BACKGROUND_IMAGE, grad_a) H(BACKGROUND_IMAGE, grad_b)
        H(BACKGROUND_IMAGE, fo[FO_IMG]) H(BACKGROUND_POSITION, bg_pos_x) H(BACKGROUND_POSITION, bg_pos_y) H(BACKGROUND_POSITION, bg_off_x) H(BACKGROUND_POSITION, bg_off_y) H(BACKGROUND_POSITION, fo[FO_POS]) H(BACKGROUND_SIZE, bg_size_mode)
        H(BACKGROUND_SIZE, bg_w) H(BACKGROUND_SIZE, bg_h) H(BACKGROUND_SIZE, fo[FO_SIZE]) H(BACKGROUND_REPEAT, bg_repeat) H(BACKGROUND_REPEAT, fo[FO_REP])
        H(BOX_SHADOW, som) H(BOX_SHADOW, shadow_color) H(BOX_SHADOW, shadow_x) H(BOX_SHADOW, shadow_y) H(BOX_SHADOW, shadow_blur) H(BOX_SHADOW, shadow_spread) H(BOX_SHADOW, ish_color) H(BOX_SHADOW, ish_x) H(BOX_SHADOW, ish_y) H(BOX_SHADOW, ish_blur) H(BOX_SHADOW, ish_spread)
        H(BOX_SHADOW, xsh_c) H(BOX_SHADOW, xsh_x) H(BOX_SHADOW, xsh_y) H(BOX_SHADOW, xsh_b) H(BOX_SHADOW, xsh_s) H(TEXT_SHADOW, tsom)
        H(TRANSFORM_ORIGIN, to_x) H(TRANSFORM_ORIGIN, to_y) H(COLUMN_COUNT, col_n) H(COLUMN_WIDTH, col_w) H(COLUMNS, col_n) H(COLUMNS, col_w) H(TABLE_LAYOUT_, tabla_fija) H(RESIZE, resize)
        H(OUTLINE, ol_w) H(OUTLINE, ol_s) H(OUTLINE, ol_c) H(OUTLINE_WIDTH, ol_w) H(OUTLINE_STYLE, ol_s) H(OUTLINE_COLOR, ol_c) H(OUTLINE_OFFSET, ol_off) H(SCROLL_BEHAVIOR, suave)
#undef H4
#undef H
    };
    int hay = 0;
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (T[i].p == prop) { memcpy((char *)st + T[i].d, (const char *)par + T[i].d, T[i].n); hay = 1; }
    return hay;
}
