// The score lists, with a small server of its own: `leaderboards`, or `leaderboards live <hash> <difficulty>` to ask the real ones through curl.
#include <assert.h>
#include <stdbool.h>
#include "../sdk/orbeats_json.h"
#include "../mods/leaderboards/boards.h"

static int g_total, g_asked;
static int score_of(int i) { return 1000000 - 7 * i; }  // The i-th best, from 0.
static enum board_result serve(void *context, const char *url, char *body, size_t size) {
    (void)context, g_asked++;
    const bool ss = strstr(url, "scoresaber.com") != NULL;
    if (strstr(url, "/info?")) return snprintf(body, size, "{\"maxScore\":1000000}"), g_total ? BOARD_OK : BOARD_NONE;
    const int per = ss ? 12 : 10, page = atoi(strstr(url, "page=") + 5);
    size_t n = (size_t)snprintf(body, size, "{\"metadata\":{\"total\":%d,\"page\":%d},\"%s\":[", g_total, page, ss ? "scores" : "data");
    for (int i = (page - 1) * per; i < page * per && i < g_total; i++)
        n += (size_t)snprintf(body + n, size - n, "%s{\"rank\":%d,\"modifiedScore\":%d,\"fullCombo\":%s,\"pp\":%d.5,\"accuracy\":0.5,\"%s\":{\"name\":\"P%d\"}}", i % per ? "," : "", i + 1, score_of(i),
                              i % 2 ? "false" : "true", i, ss ? "leaderboardPlayerInfo" : "player", i);
    snprintf(body + n, size - n, "]}");
    return BOARD_OK;
}
static enum board_result curl(void *context, const char *url, char *body, size_t size) {
    (void)context, g_asked++;
    char line[400];
    snprintf(line, sizeof(line), "curl -fsS -m 20 -A OrBeats-development '%s'", url);
    FILE *f = popen(line, "r");
    size_t n = fread(body, 1, size - 1, f);
    body[n] = 0;
    return pclose(f) ? BOARD_NONE : BOARD_OK;
}

static char body[BOARD_BODY];
static struct json_reader json;

int main(int argc, char **argv) {
    struct board b;
    char text[400];
    const struct board_row example = { .name = "Player", .accuracy = .875f, .pp = 125 };
    board_text(text, sizeof text, &example, true);
    assert(!strcmp(text, "Player 87.50% 125pp"));
    if (argc == 4) {
        for (int service = 0; service < 2; service++) for (int around = 0; around < 2; around++) {
            const struct board_reader r = { curl, NULL, body, &json };
            struct board_job job = { .service = service, .mode = "Standard", .difficulty = atoi(argv[3]), .around = around, .own = 400000 };
            strcpy(job.hash, argv[2]), g_asked = 0;
            printf("service %d, around %d: result %d", service, around, board_load(&r, &job, &b)), printf(", total %d, %d requests\n", b.total, g_asked);
            for (int i = 0; i < b.count; i++) board_text(text, sizeof(text), &b.row[i], true), printf("%s%7d  %-70s %d%s\n", i == b.special ? ">" : " ", b.row[i].rank, text, b.row[i].score, b.row[i].combo ? " FC" : "");
        }
        return 0;
    }
    const struct board_reader r = { serve, NULL, body, &json };
    for (int service = 0; service < 2; service++) {
        struct board_job job = { .service = service, .hash = "0123456789abcdef0123456789abcdef01234567", .mode = "Standard", .difficulty = 3 };
        g_total = 0, assert(board_load(&r, &job, &b) == BOARD_NONE);
        static const int totals[] = { 1, 9, 10, 11, 12, 13, 24, 95, 120, 1809, 116889 };
        for (size_t t = 0; t < sizeof(totals) / sizeof(*totals); t++) {
            g_total = totals[t], job.around = false, job.own = 0;
            for (job.page = 0; job.page * 10 < g_total && job.page < 13; job.page++) {  // Every page is whole and follows the last one.
                assert(board_load(&r, &job, &b) == BOARD_OK && b.special == -1 && b.total == g_total);
                assert(b.count == (g_total - job.page * 10 < 10 ? g_total - job.page * 10 : 10) && b.more == (g_total > job.page * 10 + 10));
                for (int i = 0; i < b.count; i++) assert(b.row[i].rank == job.page * 10 + i + 1 && b.row[i].score == score_of(b.row[i].rank - 1) && b.row[i].accuracy > 0);
            }
            job.around = true;
            for (int place = 0; place <= g_total; place += place < 40 || place > g_total - 40 ? 1 : g_total / 37 + 1) {  // Better than the one at `place`.
                job.own = score_of(place) + 3, job.page = 0, g_asked = 0;
                assert(board_load(&r, &job, &b) == BOARD_OK && b.special == (place > 4 ? 4 : place) && b.row[b.special].rank == place + 1 && b.row[b.special].score == job.own);
                assert(g_asked < 24 && !strcmp(b.row[b.special].name, "You"));
                for (int i = 1; i < b.count; i++) assert(b.row[i].score < b.row[i - 1].score);
                const int last = b.row[b.count - 1].rank;
                const bool more = b.more, own_last = b.special == b.count - 1;
                job.page = 1;
                if (more) assert(board_load(&r, &job, &b) == BOARD_OK && b.special == -1 && b.row[0].rank == last + !own_last);
            }
        }
    }
    // Names: no tags, nothing hidden, no broken characters.
    board_name(text, sizeof(text), "<b>a\x01\xE2\x80\xAE" "b\xFF\xC3\xA9"), assert(!strcmp(text, "\xE2\x80\xB9" "b\xE2\x80\xBA" "ab\xC3\xA9"));
    board_name(text, sizeof(text), "\x02"), assert(!strcmp(text, "?"));
    struct board_job bad = { .hash = "0123456789abcdef0123456789abcdef0123456/", .mode = "Standard" };
    assert(!board_url(text, sizeof(text), &bad, 1));
    // Answers that are something else, or damaged: never a crash.
    g_total = 30;
    for (unsigned seed = 1; seed < 60000; seed++) {
        serve(NULL, seed % 2 ? "https://scoresaber.com/x/scores?&page=2" : "https://api.beatleader.com/?page=2", body, sizeof(body));
        srand(seed);
        for (int i = rand() % 6 + 1; i--;) body[(size_t)rand() % strlen(body)] = (char)(rand() % 255 + 1);
        if (rand() % 3 == 0) body[(size_t)rand() % strlen(body)] = 0;
        struct json *root = json_parse(&json, body);
        struct board_row rows[12];
        int total;
        if (root) board_read(root, seed % 2 ? SCORESABER : BEATLEADER, 5, rows, 12, &total);
    }
    puts("leaderboards: all good");
}
