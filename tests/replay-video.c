// Saving a replay as a video, with stand-ins for the recorder and the gallery: the order of calls, each function missing, and each one failing.
#define MOD_ID "replays"
#define MOD_VERSION "test"
#include <assert.h>
#include "../mods/replays/mod.c"
#undef CHECK
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n%s", __LINE__, #x, journal); abort(); } } while (0)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char journal[1 << 16], calls[1024], told[1024], missing[64], failing[64];
static int fail_with;
static void log_(const char *id, const char *line) {
    pthread_mutex_lock(&lock);
    CHECK(!strcmp(id, MOD_ID));
    if (strlen(journal) + strlen(line) + 2 < sizeof(journal)) strcat(strcat(journal, line), "\n");
    pthread_mutex_unlock(&lock);
}
static int called(const char *name, int fine) {
    pthread_mutex_lock(&lock);
    strcat(strcat(calls, name), " ");
    pthread_mutex_unlock(&lock);
    return !strcmp(failing, name) ? fail_with : fine;
}
static bool file_there(void) { return access(on_disk(FILM_FILE), F_OK) == 0; }

static const char *open_path;
static void *open_heap;
static int refuse_long;
static int s_load(uint32_t id) { assert(id == 0x85 || id == 0xA6); return called(id == 0x85 ? "load" : "load2", 0); }
static int s_need(const struct film_param *p) { assert(p->size == 0x20 || p->size == 0x18); return called("need", 1800 * 0x278 + 1); }
static int s_open(const char *path, const struct film_param *p, void *heap, int size) {
    assert(heap && size >= 1800 * 0x278 + 1 && !(size & 0x3FFF) && !file_there() && p->seconds == FILM_SECONDS);
    memset(heap, 1, (size_t)size), open_path = path, open_heap = heap;
    if (refuse_long && p->size == 0x20) return called("refused", (int)0x80A80003);
    const int r = called("open", 0);
    if (r >= 0) close(open(on_disk(path), O_CREAT | O_WRONLY, 0600));
    return r;
}
static int s_start(void) { return called("start", 0); }
static int s_stop(void) { return called("stop", 0); }
static int s_close(int discard) { if (discard) unlink(on_disk(open_path)); return called(discard ? "discard" : "close", 0); }
static struct film_memory memory_given;
static int s_init(const struct film_memory *m) { memory_given = *m; return called("init", 0); }
static int s_begin(void) { return called("begin", 3); }
static int s_copy(int job, const struct film_about *about, const char *from, char *to, size_t size) {
    _Static_assert(sizeof(struct film_about) == 579 && sizeof(struct film_param) == 0x20 && sizeof(struct film_message) == 3120, "as the system has them");
    assert(job == 3 && file_there() && !strcmp(from, FILM_FILE) && !strcmp(about->type, "video/mp4") && !about->comment[0]);
    void *some = memory_given.take(100, memory_given.user);
    memset(some, 1, 100), memory_given.give(some, memory_given.user);
    snprintf(to, size, "/user/av_contents/video/1.mp4");
    return called("copy", 0);
}
static int s_finish(int job) { assert(job == 3); return called("finish", 0); }
static int s_term(void) { return called("term", 0); }
static int s_tell(int device, struct film_message *m, size_t size, int wait) { (void)device, (void)wait; assert(size == 3120); strcpy(told, m->text); return 0; }

static const struct { const char *name; void *at; } SYMBOL[] = {
    { "sceSysmoduleLoadModule", (void *)s_load }, { "sceVideoRecordingQueryMemSize2", (void *)s_need }, { "sceVideoRecordingOpen2", (void *)s_open }, { "sceVideoRecordingStart", (void *)s_start },
    { "sceVideoRecordingStop", (void *)s_stop }, { "sceVideoRecordingClose", (void *)s_close }, { "sceContentExportInit", (void *)s_init }, { "sceContentExportStart", (void *)s_begin },
    { "sceContentExportFromFile", (void *)s_copy }, { "sceContentExportFinish", (void *)s_finish }, { "sceContentExportTerm", (void *)s_term }, { "sceKernelSendNotificationRequest", (void *)s_tell } };
enum { SYMBOLS = sizeof(SYMBOL) / sizeof(*SYMBOL) };
static void *symbol(int module, const char *name) {
    for (int i = 0; i < SYMBOLS; i++) if (module == (i == 0 && listed_module ? listed_module : 40 + i) && !strcmp(SYMBOL[i].name, name) && strcmp(missing, name)) return SYMBOL[i].at;
    return NULL;
}

static void wait_done(void) {
    for (int i = 0; i < 5000 && g_film_busy; i++) usleep(1000);
    CHECK(!g_film_busy);
    CHECK(!file_there() && (!mapped || g_film_blocked));
}
static void wait_for(const char *what) { for (int i = 0; i < 5000 && g_film_busy; i++) { pthread_mutex_lock(&lock); const bool is = strstr(calls, what); pthread_mutex_unlock(&lock); if (is) return; usleep(1000); } }
static void wait_sleep(uint32_t delay) {
    for (int i = 0; i < 5000 && g_film_busy && last_sleep != delay; i++) usleep(1000);
    CHECK(last_sleep == delay);
}
static void reset(void) {
    calls[0] = told[0] = missing[0] = failing[0] = journal[0] = 0;
    refuse_long = last_sleep = 0;
    g_recorder_loaded = g_gallery_loaded = false;
}
static void whole(void) { film_open(), film_go(), wait_for("start"), film_end(true), wait_done(); }

// ---- Just enough of a level for the hooks of the mod.
static struct { void *key; int state, action; bool invalid; } results;
static int finished;
static void s_done(void *self, void *setup, void *r, BsMethod *m) { (void)self, (void)setup, (void)r, (void)m; finished++; }
static struct { void *cls, *lock, *alive; } object;
static void *s_go(void *c, BsMethod *m) { (void)m; return c; }
static struct { char head[0x18]; int64_t n; void *item[1]; } one = { .n = 1, .item = { &object } };
static void *s_children(void *c, void *t, bool all, BsMethod *m) { (void)c, (void)t, (void)all, (void)m; return &one; }
static void *id(void *x) { return x; }

struct settings { void *head[2]; uint8_t data[32]; };
static struct settings modifiers, preferences, copies[2];
static int allocated, fail_at;
static int32_t s_size(void *k) { (void)k; return sizeof(preferences); }
static void *s_new(void *k) { (void)k; return ++allocated == fail_at ? NULL : &copies[allocated - 1]; }
static void s_set(void *self, void **slot, void *value) { (void)self; *slot = value; }
static void s_setup(void *self, void *settings, void *back, bool paused, BsMethod *m) {
    (void)self, (void)back, (void)paused, (void)m;
    assert(settings == (fail_at ? &preferences : &copies[1]));
}
static void setup_replay(int fail) {
    struct { void *head[2]; int length; uint16_t text[2]; } word = { .length = 1, .text = { 'x' } };
    void *characteristic = &word;
    struct setup { void *modifiers, *practice; struct { void *characteristic; int difficulty; void *level; } key; } level = { &modifiers, NULL, { &characteristic, 1, &word } };
    f_modifiers = offsetof(struct setup, modifiers), f_practising = offsetof(struct setup, practice), f_key = offsetof(struct setup, key);
    f_mod_first = 16, f_left_handed = 16, f_auto_height = 17, f_height = 20, f_jump_type = 24, f_jump_duration = 28, f_jump_offset = 32, f_auto_restart = 36;
    il2cpp_class_instance_size = s_size, il2cpp_object_new = s_new, il2cpp_gc_wbarrier_set_field = s_set, o_setup = s_setup;
    allocated = 0, fail_at = fail;
    assert(name_of(g_name, sizeof(g_name), &level.key));
    g_wanted = true;
    hk_setup(&level, &preferences, NULL, false, NULL);
    CHECK(!g_wanted && level.modifiers == (fail ? &modifiers : &copies[0]));
    CHECK(g_mode == (fail ? IDLE : PLAY) && g_filmed == (!fail && video.now));
}

// A valid replay and two kinds of corrupt file. Exercise the actual reader, not just the validator.
static void files(void) {
    assert(!mkdir(on_disk("/data"), 0700) && !mkdir(on_disk(ORB_HOME), 0700) && !mkdir(on_disk(FOLDER), 0700));
    strcpy(g_name, "song");
    char path[192];
    path_of(path, sizeof(path), g_name);
    struct replay header = { .mark = { 'B', 'S', 'R', '2' }, .frames = 2, .score = 77 };
    const struct pose pose = { .q = { 0, 0, 0, 1 } };
    struct frame frames[2] = { { .head = pose, .saber = { pose, pose } }, { .t = 1, .head = pose, .saber = { pose, pose } } };
    int fd = bs_create(path);
    assert(fd >= 0 && transfer(write_step, fd, &header, sizeof(header)) && !load());
    assert(transfer(write_step, fd, frames, sizeof(frames)) && load() && g_info.score == 77);
    assert(write(fd, "!", 1) == 1 && !load());
    close(fd);
    memcpy(header.mark, "BSR1", 4), fd = bs_create(path);  // A file of an older version, which had no score.
    assert(fd >= 0 && transfer(write_step, fd, &header, REPLAY_OLD) && transfer(write_step, fd, frames, sizeof(frames)) && load());
    assert(!g_info.score && !memcmp(g_info.mark, REPLAY_MARK, 4) && g_info.frames == 2);
    close(fd);
    // Which of two plays stays.
    static const struct { int which, passed, score; bool kept; } play[] = { { 0, 1, 50, true }, { 0, 1, 40, true }, { 1, 1, 30, false }, { 1, 1, 60, true }, { 1, 0, 90, false }, { 0, 0, 90, false } };
    for (size_t i = 0; i < sizeof(play) / sizeof(*play); i++) {
        which.now = play[i].which, save(play[i].passed, (uint32_t)play[i].score);
        assert(read_info(g_name, &header) && (header.score == (uint32_t)play[i].score) == play[i].kept && header.cleared == 1);
    }
    which.now = 0;
    assert(!sceKernelMunmap(g_frames, BUFFER));
    g_frames = NULL;
}

// Enough of the game for BS_KEEP.
static void *class_named(const char *path) { return (void *)path; }
static void *array_new(BsClass *cls, uintptr_t n) { static char room[4][0x100]; static int used; (void)cls; return assert(used < 4 && n < 20), room[used++]; }
static uint32_t handle_new(void *object, bool pinned) { (void)object, (void)pinned; return 1; }
static void set_field(void *object, void **slot, void *value) { (void)object; *slot = value; }

int main(void) {
    static const struct orb_api api = { .size = sizeof(api), .log = log_, .class_named = class_named };
    orb = &api, module_symbol = symbol;
    il2cpp_array_new = array_new, il2cpp_gchandle_new = handle_new, il2cpp_gc_wbarrier_set_field = set_field;
    listed_module = 4097;
    CHECK(film_find(SYMBOL[0].name) == SYMBOL[0].at);
    film_diagnose();
    CHECK(strstr(journal, "ContentExport=0 VideoRecording=0 unreadable=1/1"));
    listed_module = 0;
    assert(mkdtemp(disk) && !mkdir(on_disk("/av_contents"), 0700) && !mkdir(on_disk("/av_contents/content_tmp"), 0700));

    CHECK(!video.now);
    files();
    whole();
    CHECK(!strcmp(calls, "load load2 need open start stop close init begin copy finish term ") && !strcmp(told, "The replay is in the Capture Gallery."));
    CHECK(strstr(journal, "video: recorder opened: 0") && strstr(journal, "it is /user/av_contents/video/1.mp4"));

    calls[0] = 0, whole();  // A second export does not take extra module references.
    CHECK(!strstr(calls, "load") && strstr(calls, "copy finish term"));
    reset(), refuse_long = 1, whole();  // An older recorder: the short form.
    CHECK(!strcmp(calls, "load load2 need refused need open start stop close init begin copy finish term ") && strstr(journal, "video: recorder opened: 0x80a80003"));

    for (int i = 0; i < SYMBOLS; i++) {  // Without one of the functions.
        reset(), strcpy(missing, SYMBOL[i].name), whole();
        const bool tells = i != SYMBOLS - 1;
        CHECK(strstr(journal, "could not resolve ") && strstr(journal, SYMBOL[i].name) && (tells ? strstr(told, "could not be saved") != NULL : !told[0]));
        if (strstr(missing, "sceContentExport")) CHECK(strstr(journal, "video: module list failed:"));
        CHECK(!tells || !strstr(calls, "open"));
        CHECK(!strstr(calls, "open") || strstr(calls, "close") || strstr(calls, "discard"));
    }
    static const char *const STEP[] = { "load", "load2", "need", "open", "start", "stop", "init", "begin", "copy", "finish" };
    for (size_t i = 0; i < sizeof(STEP) / sizeof(*STEP); i++) {  // One of them says no.
        reset(), strcpy(failing, STEP[i]), fail_with = (int)0x80A80002, whole();
        CHECK(strstr(told, "could not be saved") && strstr(journal, ": 0x80a80002"));
        CHECK(i < 4 || strstr(calls, "close") || strstr(calls, "discard"));
        CHECK(i < 7 || strstr(calls, "term"));
        CHECK(i < 8 || strstr(calls, "finish"));
    }
    reset(), strcpy(failing, "need"), fail_with = 65 << 20, whole();
    CHECK(!strstr(calls, "open"));
    reset(), strcpy(failing, "need"), fail_with = 0, whole();
    CHECK(!strstr(calls, "open"));
    reset(), strcpy(failing, "init"), fail_with = (int)0x809D3005, whole();  // The game has opened the gallery itself.
    CHECK(strstr(told, "is in the Capture Gallery") && !strstr(calls, "term"));

    reset(), no_memory = true, whole(), no_memory = false;
    CHECK(!strstr(calls, "open") && strstr(told, "could not"));
    reset(), no_thread = true, film_open(), no_thread = false;
    CHECK(!g_film_busy && !calls[0]);
    film_go(), film_end(true), wait_done();

    reset(), film_open(), wait_for("open"), film_end(true), wait_done();  // The level never began.
    CHECK(strstr(calls, "discard") && !strstr(calls, "start") && !strstr(calls, "copy") && !told[0]);
    reset(), film_open(), film_go(), wait_for("start"), film_open(), film_end(false), wait_done();  // Started twice, thrown away.
    CHECK(strstr(calls, "stop discard") && !strstr(calls, "copy") && strstr(journal, "still being saved"));

    reset(), clock_now = 1, film_open(), wait_sleep(5000);  // The level takes too long.
    clock_now = 1 + (FILM_WAIT + 1) * 1000000ull, wait_done(); CHECK(strstr(calls, "discard") && !strstr(calls, "start"));
    reset(), clock_now = 1, film_open(), film_go(), wait_sleep(20000);  // The song never ends.
    clock_now = 1 + FILM_SECONDS * 1000000ull, wait_done(); CHECK(strstr(calls, "stop close") && strstr(calls, "copy"));
    clock_now = 0;

    // ---- The hooks: the end of a level, and a restart.
    void *code_go = (void *)s_go, *code_children = (void *)s_children;
    o_finish = s_done, m_comp_tr = &code_go, m_comp_go = &code_go, m_comp_children = &code_children;
    il2cpp_class_get_type = il2cpp_type_get_object = id;
    f_end_state = offsetof(__typeof__(results), state), f_end_action = offsetof(__typeof__(results), action), f_invalid = offsetof(__typeof__(results), invalid);
    reset(), video.now = 1, setup_replay(1), setup_replay(2);
    CHECK(!g_film_busy && !calls[0]);
    setup_replay(0), begin(&object), wait_for("start");
    results.action = 2, hk_finish(NULL, NULL, &results, NULL), wait_done();  // Restarted: the first one is thrown away, and a new one begins.
    CHECK(g_mode == PLAY && strstr(calls, "discard") && results.invalid && !told[0]);
    reset(), begin(&object), wait_for("start");
    results.action = 0, results.state = 1, hk_finish(NULL, NULL, &results, NULL), wait_done();
    CHECK(g_mode == IDLE && finished == 2 && strstr(calls, "copy") && strstr(told, "is in the"));
    reset(), video.now = 0, setup_replay(0), begin(&object), hk_finish(NULL, NULL, &results, NULL), wait_done();
    CHECK(!calls[0]);

    reset(), results.invalid = false, one.n = 0, g_mode = PLAY, g_filmed = true;
    film_open(), wait_for("open"), begin(&object), hk_finish(NULL, NULL, &results, NULL), wait_done();
    CHECK(results.invalid && g_mode == IDLE && !strstr(calls, "copy"));

    reset(), film_open(), film_go(), wait_for("start"), module_stop(0, NULL);
    CHECK(!g_joinable && !g_film_busy && !mapped && !file_there() && strstr(calls, "stop discard") && !strstr(calls, "copy"));

    // A failed close may leave the recorder using the mapping. Never free it under the recorder or open another one.
    reset(), strcpy(failing, "close"), fail_with = -1, whole();
    CHECK(g_film_blocked && mapped && !strstr(calls, "copy") && strstr(told, "could not"));
    reset(), film_open(), module_stop(0, NULL);
    CHECK(!g_film_busy && !calls[0]);
    assert(!sceKernelMunmap(open_heap, (size_t)mapped));
    puts("all good");
}
