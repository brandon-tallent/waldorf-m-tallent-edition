/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "display.h"
#include "event_ring.h"
#include "panel.h"
#include "host_data.h"
#include "part_record.h"
#include <stddef.h>
/* The page classes inherit a vtable-carrying head and are checked by offsetof. */
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

/* Strings of the data tables arrive as bytes or words; text APIs take char. */
#define S(table) reinterpret_cast<const char *>(table)

/* Byte-offset access to a field of an object whose layout is not declared here. */
template <typename T>
static inline T &at(void *base, unsigned offset)
{
	return *reinterpret_cast<T *>(static_cast<uint8_t *>(base) + offset);
}

/* Head shared by the widgets and by the objects that act as a drawing area (popup_window, the page
   area objects): vtable, rectangle and the display it draws on. */
class WidgetBase {
public:
	virtual void draw() = 0;	/* slot 0 */
	virtual void update() = 0;	/* slot 1: update or redraw; the screens and panels hide */
	uint16_t x, y, width, height;	/* +4 */
	LcdBus *display;		/* +12 */
};

/* Bar widget (display_widget_vtable: slot 0 widget_update_redraw, 1 widget_redraw, 2
   widget_clear_bar_interior). A 130 x 13 pixel bar drawn from `value`. */
class BarWidget : public WidgetBase {
public:
	void draw() override LABEL(widget_update_redraw);
	void update() override LABEL(widget_redraw);
	virtual void clear_interior() LABEL(widget_clear_bar_interior);
	uint8_t reserved16;
	uint8_t pad17[3];
	int32_t param;			/* +20: sound parameter number, -1 none */
	int32_t value;			/* +24: parameter value, then bar pixels 0..127 */
};

static_assert(sizeof(BarWidget) == 28, "BarWidget");
extern BarWidget value_bar;	/* the bar of the sound edit readout, after screen_root */

enum WidgetAlign {
	WIDGET_ALIGN_LEFT = 0,
	WIDGET_ALIGN_RIGHT = 2,
};

class LabelWidget : public WidgetBase {
public:
	__attribute__((always_inline)) LabelWidget(const LabelWidget &) = default;
	__attribute__((always_inline)) LabelWidget &operator=(const LabelWidget &) = default;
	static constexpr unsigned STYLE_SIZE = 20;	/* foreground to type, with the padding after it */
	void draw() override LABEL(popup_show);
	void update() override LABEL(widget_draw_if_dirty);
	uint16_t foreground;		/* +16 */
	uint16_t background;		/* +18 */
	BitmapFont *font;		/* +20: bitmap font (type 0 only) */
	int32_t align;			/* +24 */
	uint8_t pad_x;			/* +28 */
	uint8_t pad_right;		/* +29 */
	uint8_t pad_y;			/* +30 */
	uint8_t pad_bottom;		/* +31 */
	union {
		uint8_t type;		/* +32 */
		uint32_t type_word;	/* the constructor stores type and the three bytes after it at once */
	};
	const char *text;		/* +36 */
	int32_t last_a;			/* +40: -999 (none) after a popup draw */
	int32_t last_b;			/* +44 */
	uint16_t text_width;		/* +48: pixel width of the text drawn last (type 0) */
	uint8_t dirty;			/* +50 */
	uint8_t reserved51;
};

static_assert(sizeof(LabelWidget) == 52, "LabelWidget");

/* The popup window (status_panel_vtable): a frame with a title and two text lines. */
class StatusPanel : public WidgetBase {
public:
	void draw() override LABEL(panel_draw_frame);
	void update() override LABEL(status_panel_hide);
	LabelWidget title;		/* +16 */
	LabelWidget line1;		/* +68 */
	LabelWidget line2;		/* +120 */
};

static_assert(sizeof(StatusPanel) == 172, "StatusPanel");
void widget_draw(LabelWidget *w) LABEL(widget_draw);
void widget_redraw_and_clear(LabelWidget *w) LABEL(widget_redraw_and_clear);
void widget_scale_value(BarWidget *w) LABEL(widget_scale_value);

/* ---- layout constants of the pages ---- */
enum UiLayout {
	LCD_WIDTH = 320,
	LIST_ROWS = 8,
};

enum PanelControl {
	BTN_RECALL = 11,
	ENC_VALUE0 = 12,	/* value encoders 0..3 = 12..15 */
};

/* ---- shared UI objects ---- */
extern StatusPanel popup_window;

/* ui_task_ctx (0x20000448): root view and Screen Task handle. */
struct UiTaskCtx {
	void *root;			/* +0: root view object (vtable slot 0 redraw all, 1 update) */
	void *queue;			/* +4: the queue of the 1.11 Screen Task; not used */
	void *task;			/* +8 */
};

extern UiTaskCtx ui_task_ctx;

/* Screen Task queue. */
void screen_queue_post_update() LABEL(screen_queue_post_update);

void screen_queue_post_redraw() LABEL(screen_queue_post_redraw);

/* ui_set_text: points a text widget at a string (kept by pointer) and marks it for redraw unless the
   string equals the current text. */
void ui_set_text(LabelWidget *w, const char *text) LABEL(ui_set_text);

/* A page or view of the UI: the base of every page class. The slots it does not override do nothing. */
class Page {
public:
	virtual void open() LABEL(ui_method_nop);	/* 0: open or initialise */
	virtual void tick();				/* 1 */
	virtual void enter();				/* 2 */
	virtual void leave();				/* 3 */
	virtual void select_voice_page();		/* 4 */
	virtual void handle_event(int code, int value, int type);	/* 5 */
};

/* The views of the sound and Multi pages: a parameter change, the graph and a page refresh. */
class View : public Page {
public:
	virtual void param_changed(int param);		/* 6 */
	virtual void update_graph() LABEL(view_noop);	/* 7 */
	virtual void refresh(int number);		/* 8 */
};

/* A section page of the sound edit view (ARP, ENV, LFO, MIX, OSC, VCA, VCF, WAV, voice allocation). */
class SectionPage : public View {
public:
	// methods of SectionPage
	void handle_event(int code, int value, int type) override LABEL(page_handle_event);
	void refresh(int subpage) override LABEL(page_refresh);
	virtual void set_subpage(unsigned subpage) = 0;	/* 9 */
};

/* The sound edit view: the container of the section pages. */
class SoundView : public Page {
public:
	// methods of SoundView
	virtual void apply_sound() LABEL(sound_view_apply_sound);
	void handle_event(int code, int value, int type) override LABEL(sound_view_handle_event);
	void select_voice_page() override LABEL(sound_view_select_voice_page);
	void leave() override LABEL(sound_view_leave);
	void enter() override LABEL(sound_view_enter);
	void tick() override LABEL(sound_view_tick);
	void open() override LABEL(sound_view_open);
};

class ScreenRoot;
class MainView;

/* Eight-row list page (system menu and settings pages): slot 6 builds the rows of a menu. */
class ListPage : public Page {
public:
	// methods of ListPage
	void leave() override LABEL(list_page_leave);
	void enter() override LABEL(list_page_enter);
	virtual void build(uint32_t number) = 0;	/* 6 */
	uint32_t number;		/* +4: the menu or settings page shown */
	uint32_t item_count;		/* +8: handed to build when the page is entered */
	uint8_t reserved12[2];
	int16_t selected_row;		/* +14: negative = none */
	uint8_t reserved16[96];
	uint8_t has_parts;		/* +112 */
	uint8_t reserved113[3];
	ScreenRoot *rows;		/* +116 */
};

static_assert(__builtin_offsetof(ListPage, rows) == 116, "ListPage");
void list_page_mark_row(ListPage *page) LABEL(list_page_mark_row);
void progress_bar_draw(int percent) LABEL(progress_bar_draw);
void progress_dialog_open() LABEL(progress_dialog_open);

/* Encoder cell (widget_pair_vtable, 136 bytes): a parameter name and its value. Its constructor is out of
   line (pair_widget_init). */
class ParamCell : public WidgetBase {
public:
	ParamCell(int x);
	// methods of ParamCell
	void update() override LABEL(param_widget_refresh);
	void draw() override LABEL(widget_pair_draw);
	int kind;			/* +16 CELL_KIND: 0 sound parameter, 1 Multi parameter, 2 from the constructor */
	PartRecord *record;		/* +20 CELL_RECORD: part record holding the value */
	int param;			/* +24 CELL_PARAM: SP_NONE (-1) if unbound */
	uint8_t name_done;		/* +28 nonzero skips the name pass */
	uint8_t highlight;		/* +29 outline in COLOR_SLOT_BG_ALT */
	uint8_t dimmed;			/* +30 drawn in COLOR_INACTIVE (features/param_inactive.cpp); 1.11 leaves it 0 */
	uint8_t pad;
	LabelWidget name_label;		/* +32 */
	LabelWidget value_label;	/* +84 */
};

static_assert(sizeof(ParamCell) == 136, "ParamCell");
static_assert(offsetof(ParamCell, value_label) == 84, "ParamCell");

/* The strip of four encoder cells along the bottom of a root screen (gui_panel_vtable). Its constructor
   is out of line (gui_panel_ctor). */
class ParamStrip : public WidgetBase {
public:
	ParamStrip();
	// methods of ParamStrip
	void update() override LABEL(param_slots_draw);
	void draw() override LABEL(param_strip_draw_frame);
	ParamCell cells[4];		/* +16 */
};

static_assert(sizeof(ParamStrip) == 560, "ParamStrip");

/* The two-line readout of the last edited parameter (readout_vtable). */
class ParamReadout : public WidgetBase {
public:
	// methods of ParamReadout
	void update() override LABEL(param_readout_update);
	void draw() override LABEL(readout_draw_if_enabled);
	BarWidget *pane;		/* +16: the value bar; receives the parameter (+20) and its value (+24) */
	int param;			/* +20 negative blanks both labels */
	uint8_t pending;		/* +24 */
	uint8_t pad1[3];
	LabelWidget title;		/* +28 */
	LabelWidget value;		/* +80 */
	char title_text[32];		/* +132 */
	char value_text[32];		/* +164 */
	uint8_t enabled;		/* +196 0 = do nothing */
	uint8_t suppress_redraw;	/* +197 */
	uint8_t pad198[2];
};

static_assert(offsetof(ParamReadout, title_text) == 132, "ParamReadout");
static_assert(offsetof(ParamReadout, enabled) == 196, "ParamReadout");
static_assert(sizeof(ParamReadout) == 200, "ParamReadout");

/* Head of the root screens: four text lines at the top. The derived screens give their colours. */
class RootScreen : public WidgetBase {
public:
	LabelWidget title;		/* +16 ROOT_TITLE */
	LabelWidget page_title;		/* +68 ROOT_PAGE_TITLE */
	LabelWidget slot;		/* +120 ROOT_SLOT */
	LabelWidget arrangement;	/* +172 ROOT_ARRANGEMENT */
};

static_assert(sizeof(RootScreen) == 224, "RootScreen");

/* screen_root (list_screen_vtable): the list pages' screen, a hint line and eight rows of label, value
   and marker, then the value bar the sound edit readout also uses. */
class ScreenRoot : public RootScreen {
public:
	__attribute__((noinline)) ScreenRoot();
	// methods of ScreenRoot
	void update() override LABEL(list_screen_hide);
	void draw() override LABEL(list_screen_show);
	LabelWidget hint;		/* SR_HINT 224 */
	LabelWidget labels[LIST_ROWS];	/* SR_LABELS 276 */
	LabelWidget values[LIST_ROWS];	/* SR_VALUES 692 */
	LabelWidget markers[LIST_ROWS];	/* SR_MARKERS 1108 */
	volatile uint8_t shown;		/* +1524: list_screen_show sets it, list_screen_hide clears it */
	volatile uint8_t labels_hidden;	/* +1525 */
	uint8_t pad1526[2];
};

static_assert(__builtin_offsetof(ScreenRoot, markers) == 1108, "ScreenRoot");
static_assert(sizeof(ScreenRoot) == 1528, "ScreenRoot");

/* sound_edit_page (sound_view_widget_vtable): the root screen of the sound edit pages. */
class SoundViewRoot : public RootScreen {
public:
	__attribute__((always_inline)) SoundViewRoot();
	// methods of SoundViewRoot
	void update() override LABEL(sound_view_update);
	void draw() override LABEL(sound_view_redraw);
	ParamStrip strip;		/* +224 ROOT_CELL_GROUP */
	ParamReadout readout;		/* +784 */
	LabelWidget sound_name;		/* +984 ROOT_SOUND_NAME */
	class MainView *main_view;	/* +1036: the main view drawing object */
	uint8_t flag1040, flag1041;	/* flags of the bytes after the page */
	uint8_t pad1042[2];
};

static_assert(__builtin_offsetof(SoundViewRoot, sound_name) == 984, "SoundViewRoot");
static_assert(sizeof(SoundViewRoot) == 1044, "SoundViewRoot");
extern SoundViewRoot sound_edit_page;

/* The main view drawing object: the waveform, envelope and
   mix area of the main page; MV_* offsets. */
/* A zeroed byte array that is cleared by its own constructor. */
template <int N>
struct ClearedBytes {
	char bytes[N];
};

class MainView : public WidgetBase {
public:
	void draw() override LABEL(main_view_invalidate_entry);
	void update() override LABEL(main_view_update_entry);
	static constexpr float MIX_BAR_SCALE = 0.5625f;
	float filter_table[128];	/* +16 */
	uint8_t group_active;		/* +528 */
	uint8_t pad529[3];
	float curve[101];		/* +532: the graph values and a copy of the last */
	ClearedBytes<12> rate_text;		/* +936 */
	ClearedBytes<10> value_text[4];		/* +948 */
	ClearedBytes<5> amount_text[6];		/* +988 */
	ClearedBytes<5> clock_source;		/* +1018 */
	ClearedBytes<8> tempo_text;		/* +1023 */
	ClearedBytes<7> transport_text;		/* +1031 */
	ClearedBytes<16> text1038;
	uint8_t transport_running;	/* +1054 */
	ClearedBytes<17> wave_text[4];		/* +1055: name 1, name 2, wave 1, wave 2 */
	uint8_t pad1123;
	ClearedBytes<16> mix_levels;		/* +1124 */
	float mix_bar_scale;		/* +1140: mix bar height per unit */
	int16_t amount_values[6];	/* +1144 */
	ClearedBytes<12> reserved1156;
	ClearedBytes<17> pattern_text;		/* +1168 */
	uint8_t pad1185;
	ClearedBytes<8> status_text[5];		/* +1186 */
	ClearedBytes<4> reserved1226;
	ClearedBytes<4> part_voices;		/* +1230 */
	ClearedBytes<4> part_active;		/* +1234 */
	ClearedBytes<4> part_off_drawn;	/* +1238 */
	uint8_t pad1242[2];
	int32_t kind;			/* +1244 */
	volatile uint8_t drawn, full_redraw, redraw, data_changed;	/* +1248 */
	volatile uint8_t flag1252;
	uint8_t pad1253[3];
	int32_t reserved1256;
};

static_assert(__builtin_offsetof(MainView, mix_bar_scale) == 1140, "MainView");
static_assert(__builtin_offsetof(MainView, rate_text) == 936, "MainView");
static_assert(__builtin_offsetof(MainView, pattern_text) == 1168, "MainView");
static_assert(__builtin_offsetof(MainView, kind) == 1244, "MainView");
static_assert(sizeof(MainView) == 1260, "MainView");
extern MainView stat_flags;

/* features/knob_pickup.cpp. */
void pot_param_set(int param, int position) LABEL(pot_param_set);

/* ---- event dispatch ---- */
void ui_dispatch_event(void *ctx, int code, int value, int type) LABEL(ui_dispatch_event);
