/* Count the memory rrd_graph_script holds for a graph argument: nothing may
 * be left when it returns with an error. */
#include "rrd_tool.h"
#include "rrd_graph.h"

static long held;

static char *count_strdup(
    const char *s)
{
    char     *copy = malloc(strlen(s) + 1);

    if (copy != NULL) {
        strcpy(copy, s);
        held++;
    }
    return copy;
}

static void *count_realloc(
    void *ptr,
    size_t size)
{
    void     *grown = realloc(ptr, size);

    if (ptr == NULL && grown != NULL)
        held++;
    return grown;
}

static void count_free(
    void *ptr)
{
    if (ptr != NULL)
        held--;
    free(ptr);
}

#undef strdup
#define strdup count_strdup
#define realloc count_realloc
#define free count_free
#include "../src/rrd_graph_helper.c"
#undef strdup
#undef realloc
#undef free

static int check(
    const char *arg,
    const char *message)
{
    static image_desc_t im;
    const char *argv[1];

    argv[0] = arg;
    held = 0;
    rrd_clear_error();
    rrd_graph_script(1, argv, &im, 0);
    if (!rrd_test_error() || strstr(rrd_get_error(), message) == NULL) {
        fprintf(stderr, "'%s': unexpected error '%s'\n", arg,
                rrd_get_error());
        return 1;
    }
    if (held != 0) {
        fprintf(stderr, "'%s': %ld allocations left\n", arg, held);
        return 1;
    }
    return 0;
}

int main(
    void)
{
    return check("NOSUCH:a:b", "is not a valid function name") |
        check("LINE1:1:2:3:4:5:6:7:8:9:10:11", "too many positional arguments");
}
