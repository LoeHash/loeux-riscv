/* The Lsh Shell
 *      check link: https://github.com/brenns10/lsh
 *      respect!
 */

#include <ulib.h>
#include <stdio.h>
#include <malloc.h>

#define LSH_MAX_LINE 1024       // 命令行最大长度
#define LSH_MAX_ARGS 64         // 最大参数个数
#define LSH_HIST_MAX 64         // 历史命令条数
#define LSH_COMP_MAX 256        // 补全候选上限

static void write_str(const char *s);
static void put_raw(char c);

int lsh_cd(char **args);
int lsh_help(char **args);
int lsh_exit(char **args);
int lsh_clear(char **args);
int lsh_cost(char **args);

char *builtin_str[] = {"cd", "help", "exit", "clear", "$COST"};
int (*builtin_func[])(char **) = {&lsh_cd, &lsh_help, &lsh_exit, &lsh_clear, &lsh_cost};

int lsh_num_builtins()
{
        return sizeof(builtin_str) / sizeof(char *);
}

static uint64_t tick_usec_num = 1;
static uint64_t tick_usec_den = 1;
static int tick_calibrated = 0;

static long long last_cmd_total_ticks = -1;
static long long last_cmd_fork_ticks = -1;
static char last_cmd_name[LSH_MAX_LINE];

static long long now_tick(void)
{
        return (long long)get_tick();
}

static long long ticks_to_usec(long long ticks)
{
        if (ticks < 0)
                return ticks;
        return (long long)(((uint64_t)ticks * tick_usec_num) / tick_usec_den);
}

int lsh_cd(char **args)
{
        if (args[1] == NULL)
        {
                printf("lsh: expected argument to \"cd\"\n");
        }
        else
        {
                if (chdir(args[1]) != 0)
                {
                        printf("lsh: cd failed\n");
                }
        }
        return 1;
}

int lsh_help(char **args)
{
        int i;
        printf("Stephen Brennan's LSH\n");
        printf("Type program names and arguments, and hit enter.\n");
        printf("The following are built in:\n");
        for (i = 0; i < lsh_num_builtins(); i++)
        {
                printf("  %s\n", builtin_str[i]);
        }
        printf("Use the man command for information on other programs.\n");
        return 1;
}

int lsh_exit(char **args)
{
        return 0;
}

int lsh_clear(char **args)
{
        write_str("\033[2J\033[H");
        return 1;
}

int lsh_cost(char **args)
{
        if (args[1] && strcmp(args[1], "reset") == 0)
        {
                last_cmd_total_ticks = -1;
                last_cmd_fork_ticks = -1;
                last_cmd_name[0] = '\0';
                printf("$COST: reset\n");
                return 1;
        }

        if (args[1] && strcmp(args[1], "calib") == 0)
        {
                if (args[2])
                {
                        uint64_t hz = 0;
                        const char *p = args[2];
                        while (*p >= '0' && *p <= '9')
                                hz = hz * 10 + (uint64_t)(*p++ - '0');
                        if (hz > 0)
                        {
                                tick_usec_num = 1000000ULL;
                                tick_usec_den = hz;
                                tick_calibrated = 1;
                                printf("$COST: tick freq = %llu Hz (1 tick = %.6f us)\n",
                                       (unsigned long long)hz,
                                       1000000.0 / (double)hz);
                                return 1;
                        }
                }
                printf("usage: $COST calib <tick_per_sec>\n");
                return 1;
        }

        if (last_cmd_total_ticks < 0)
        {
                printf("lsh: $COST: no previous command timed\n");
                return 1;
        }

        if (tick_calibrated)
        {
                printf("$COST %s: fork=%lld ticks (%lld us), total=%lld ticks (%lld us)\n",
                       last_cmd_name,
                       last_cmd_fork_ticks,
                       ticks_to_usec(last_cmd_fork_ticks),
                       last_cmd_total_ticks,
                       ticks_to_usec(last_cmd_total_ticks));
        }
        else
        {
                printf("$COST %s: fork=%lld ticks, total=%lld ticks (uncalibrated)\n",
                       last_cmd_name,
                       last_cmd_fork_ticks,
                       last_cmd_total_ticks);
        }
        return 1;
}

int lsh_launch(char **args)
{
        pid_t pid;
        int status;
        long long t0, t_fork, t1;

        t0 = now_tick();

        pid = fork();
        t_fork = now_tick();

        if (pid == 0)
        {
                if (execvp(args[0], args) == -1)
                {
                        printf("lsh: command \"%s\" not found\n", args[0]);
                }
                exit(1);
        }
        else if (pid < 0)
        {
                printf("lsh: fork failed\n");
                return 1;
        }
        else
        {
                waitpid(pid, &status);
        }

        t1 = now_tick();

        last_cmd_fork_ticks = t_fork - t0;
        last_cmd_total_ticks = t1 - t0;
        strncpy(last_cmd_name, args[0], LSH_MAX_LINE - 1);
        last_cmd_name[LSH_MAX_LINE - 1] = '\0';

        return 1;
}

int lsh_execute(char **args)
{
        int i;

        if (args[0] == NULL)
        {
                return 1;
        }

        for (i = 0; i < lsh_num_builtins(); i++)
        {
                if (strcmp(args[0], builtin_str[i]) == 0)
                {
                        return (*builtin_func[i])(args);
                }
        }

        return lsh_launch(args);
}

#define CSI_EL "\033[K"

static void put_raw(char c)
{
        write(1, &c, 1);
}

static void write_str(const char *s)
{
        if (s)
                write(1, (void *)s, strlen(s));
}

static const char *lsh_prompt(void)
{
        return "# ";
}

static char line_buf[LSH_MAX_LINE];
static int line_len;
static int line_cursor;

static char history[LSH_HIST_MAX][LSH_MAX_LINE];
static int hist_count = 0;
static int hist_head = 0;
static int hist_idx = -1;
static char hist_saved[LSH_MAX_LINE];

static void lsh_redraw(int full)
{
        write_str("\r");
        write_str(lsh_prompt());
        write(1, line_buf, line_len);
        if (full)
                write_str(CSI_EL);
        write_str("\r");
        write_str(lsh_prompt());
        write(1, line_buf, line_cursor);
}

static void lsh_insert(char c)
{
        if (line_len >= LSH_MAX_LINE - 1)
                return;
        memmove(line_buf + line_cursor + 1, line_buf + line_cursor,
                line_len - line_cursor);
        line_buf[line_cursor] = c;
        line_cursor++;
        line_len++;
        lsh_redraw(1);
}

static void lsh_backspace(void)
{
        if (line_cursor == 0)
                return;
        memmove(line_buf + line_cursor - 1, line_buf + line_cursor,
                line_len - line_cursor);
        line_cursor--;
        line_len--;
        lsh_redraw(1);
}

static void lsh_delete(void)
{
        if (line_cursor >= line_len)
                return;
        memmove(line_buf + line_cursor, line_buf + line_cursor + 1,
                line_len - line_cursor - 1);
        line_len--;
        lsh_redraw(1);
}

static void lsh_cursor_left(void)
{
        if (line_cursor > 0)
        {
                line_cursor--;
                lsh_redraw(0);
        }
}

static void lsh_cursor_right(void)
{
        if (line_cursor < line_len)
        {
                line_cursor++;
                lsh_redraw(0);
        }
}

static void lsh_cursor_home(void)
{
        line_cursor = 0;
        lsh_redraw(0);
}

static void lsh_cursor_end(void)
{
        line_cursor = line_len;
        lsh_redraw(0);
}

static void lsh_clear_line(void)
{
        line_len = 0;
        line_cursor = 0;
        lsh_redraw(1);
}

static void lsh_set_line(const char *s)
{
        int n = strlen(s);
        if (n >= LSH_MAX_LINE)
                n = LSH_MAX_LINE - 1;
        memcpy(line_buf, s, n);
        line_buf[n] = '\0';
        line_len = n;
        line_cursor = n;
        lsh_redraw(1);
}

static void hist_add(const char *line)
{
        if (line[0] == '\0')
                return;
        if (hist_count > 0)
        {
                int last = (hist_head - 1 + LSH_HIST_MAX) % LSH_HIST_MAX;
                if (strcmp(history[last], line) == 0)
                        return;
        }
        strncpy(history[hist_head], line, LSH_MAX_LINE - 1);
        history[hist_head][LSH_MAX_LINE - 1] = '\0';
        hist_head = (hist_head + 1) % LSH_HIST_MAX;
        if (hist_count < LSH_HIST_MAX)
                hist_count++;
}

static const char *hist_prev(void)
{
        if (hist_count == 0)
                return NULL;
        if (hist_idx == -1)
        {
                memcpy(hist_saved, line_buf, line_len);
                hist_saved[line_len] = '\0';
                hist_idx = (hist_head - 1 + LSH_HIST_MAX) % LSH_HIST_MAX;
        }
        else
        {
                int next = (hist_idx - 1 + LSH_HIST_MAX) % LSH_HIST_MAX;
                if (hist_count < LSH_HIST_MAX)
                {
                        if (next < 0 || next >= hist_count)
                                return NULL;
                }
                else
                {
                        if (next == hist_head)
                                return NULL;
                }
                hist_idx = next;
        }
        return history[hist_idx];
}

static const char *hist_next(void)
{
        if (hist_idx == -1)
                return NULL;
        if (hist_idx == (hist_head - 1 + LSH_HIST_MAX) % LSH_HIST_MAX &&
            hist_count > 0)
        {
                hist_idx = -1;
                return hist_saved;
        }
        hist_idx = (hist_idx + 1) % LSH_HIST_MAX;
        if (hist_count < LSH_HIST_MAX && hist_idx >= hist_count)
        {
                hist_idx = -1;
                return hist_saved;
        }
        return history[hist_idx];
}

static char *comp_cands[LSH_COMP_MAX];
static int comp_n;

static void comp_reset(void)
{
        int i;
        for (i = 0; i < comp_n; i++)
                free(comp_cands[i]);
        comp_n = 0;
}

static void comp_add(const char *name)
{
        int i;
        if (comp_n >= LSH_COMP_MAX)
                return;
        for (i = 0; i < comp_n; i++)
                if (strcmp(comp_cands[i], name) == 0)
                        return;
        comp_cands[comp_n] = malloc(strlen(name) + 1);
        if (comp_cands[comp_n])
        {
                strcpy(comp_cands[comp_n], name);
                comp_n++;
        }
}

static int comp_filter(const char *prefix, char **out, int max)
{
        int i, n = 0, plen = strlen(prefix);
        for (i = 0; i < comp_n && n < max; i++)
        {
                if (plen == 0 || strncmp(comp_cands[i], prefix, plen) == 0)
                {
                        if (out)
                                out[n] = comp_cands[i];
                        n++;
                }
        }
        return n;
}

static void collect_commands(void)
{
        int i;
        const char *path;
        const char *p;

        comp_reset();

        for (i = 0; i < lsh_num_builtins(); i++)
                comp_add(builtin_str[i]);

        path = get_path();
        p = path;
        while (*p)
        {
                const char *seg = p;
                const char *sep = p;
                int dirlen;
                while (*sep && *sep != ':')
                        sep++;
                dirlen = (int)(sep - seg);

                if (dirlen > 0)
                {
                        char dir[128];
                        int fd;
                        if (dirlen >= (int)sizeof(dir))
                                dirlen = sizeof(dir) - 1;
                        memcpy(dir, seg, dirlen);
                        dir[dirlen] = '\0';

                        fd = open(dir, O_READ);
                        if (fd >= 0)
                        {
                                struct dirent entries[8];
                                int n;
                                while ((n = getdents(fd, entries,
                                                      sizeof(entries))) > 0)
                                {
                                        int cnt = n / (int)sizeof(struct dirent);
                                        int j;
                                        for (j = 0; j < cnt; j++)
                                        {
                                                const char *nm =
                                                    entries[j].d_name;
                                                if (nm[0] == '.')
                                                        continue;
                                                comp_add(nm);
                                        }
                                }
                                close(fd);
                        }
                }

                if (*sep == '\0')
                        break;
                p = sep + 1;
        }
}

static void collect_files(void)
{
        int fd;
        comp_reset();

        fd = open(".", O_READ);
        if (fd < 0)
                return;
        struct dirent entries[8];
        int n;
        while ((n = getdents(fd, entries, sizeof(entries))) > 0)
        {
                int cnt = n / (int)sizeof(struct dirent);
                int j;
                for (j = 0; j < cnt; j++)
                {
                        const char *nm = entries[j].d_name;
                        if (nm[0] == '.')
                                continue;
                        comp_add(nm);
                }
        }
        close(fd);
}

static int common_prefix_len(char **cands, int n)
{
        int i, j;
        int maxlen = strlen(cands[0]);
        for (i = 1; i < n; i++)
        {
                int l = strlen(cands[i]);
                if (l < maxlen)
                        maxlen = l;
        }
        for (j = 0; j < maxlen; j++)
        {
                char c = cands[0][j];
                for (i = 1; i < n; i++)
                        if (cands[i][j] != c)
                                return j;
        }
        return maxlen;
}

static int word_start(void)
{
        int i = line_cursor - 1;
        while (i >= 0 && line_buf[i] != ' ' && line_buf[i] != '\t')
                i--;
        return i + 1;
}

static int is_first_word(void)
{
        int i;
        for (i = 0; i < line_cursor; i++)
                if (line_buf[i] == ' ' || line_buf[i] == '\t')
                        return 0;
        return 1;
}

static void lsh_complete(void)
{
        int ws = word_start();
        int wlen = line_cursor - ws;
        char prefix[LSH_MAX_LINE];
        char *matched[LSH_COMP_MAX];
        int n, i;
        int first = is_first_word();

        if (wlen >= (int)sizeof(prefix))
                wlen = sizeof(prefix) - 1;
        memcpy(prefix, line_buf + ws, wlen);
        prefix[wlen] = '\0';

        if (first)
                collect_commands();
        else
                collect_files();

        n = comp_filter(prefix, matched, LSH_COMP_MAX);

        if (n == 0)
        {
                comp_reset();
                return;
        }

        if (n == 1)
        {
                const char *full = matched[0];
                int flen = strlen(full);
                int insert_len = flen - wlen;
                if (line_len + insert_len + 1 >= LSH_MAX_LINE)
                {
                        comp_reset();
                        return;
                }
                memmove(line_buf + ws + flen, line_buf + line_cursor,
                        line_len - line_cursor);
                memcpy(line_buf + ws, full, flen);
                line_buf[ws + flen] = ' ';
                line_len += insert_len + 1;
                line_cursor = ws + flen + 1;
                lsh_redraw(1);
                comp_reset();
                return;
        }

        {
                int cpl = common_prefix_len(matched, n);
                if (cpl > wlen)
                {
                        int insert_len = cpl - wlen;
                        if (line_len + insert_len < LSH_MAX_LINE)
                        {
                                memmove(line_buf + ws + cpl,
                                        line_buf + line_cursor,
                                        line_len - line_cursor);
                                memcpy(line_buf + ws + wlen,
                                       matched[0] + wlen, insert_len);
                                line_len += insert_len;
                                line_cursor = ws + cpl;
                                lsh_redraw(1);
                        }
                        comp_reset();
                        return;
                }
        }

        write_str("\r\n");
        for (i = 0; i < n; i++)
        {
                write_str(matched[i]);
                put_raw(' ');
        }
        write_str("\r\n");
        lsh_redraw(1);
        comp_reset();
}

static int read_raw(char *out)
{
        return read(0, out, 1) == 1 ? 1 : -1;
}

char *lsh_read_line(void)
{
        line_len = 0;
        line_cursor = 0;
        hist_idx = -1;
        line_buf[0] = '\0';

        write_str(lsh_prompt());

        while (1)
        {
                char c;
                if (read_raw(&c) != 1)
                {
                        write_str("\r\n");
                        exit(0);
                }

                if (c == '\033')
                {
                        char s1, s2;
                        if (read_raw(&s1) != 1)
                                continue;
                        if (s1 != '[')
                                continue;
                        if (read_raw(&s2) != 1)
                                continue;
                        switch (s2)
                        {
                        case 'A':
                        {
                                const char *h = hist_prev();
                                if (h)
                                        lsh_set_line(h);
                                break;
                        }
                        case 'B':
                        {
                                const char *h = hist_next();
                                if (h)
                                        lsh_set_line(h);
                                break;
                        }
                        case 'C':
                                lsh_cursor_right();
                                break;
                        case 'D':
                                lsh_cursor_left();
                                break;
                        case 'H':
                                lsh_cursor_home();
                                break;
                        case 'F':
                                lsh_cursor_end();
                                break;
                        case '3':
                        {
                                char s3;
                                if (read_raw(&s3) == 1 && s3 == '~')
                                        lsh_delete();
                                break;
                        }
                        default:
                                break;
                        }
                        continue;
                }

                if (c == '\r' || c == '\n')
                {
                        line_buf[line_len] = '\0';
                        write_str("\r\n");
                        hist_add(line_buf);
                        return line_buf;
                }

                if (c == '\t')
                {
                        lsh_complete();
                        continue;
                }

                if (c == 0x7f || c == '\b')
                {
                        lsh_backspace();
                        continue;
                }

                if (c == 0x0c)
                {
                        write_str("\033[2J\033[H");
                        lsh_redraw(1);
                        continue;
                }

                if (c == 0x15)
                {
                        lsh_clear_line();
                        continue;
                }

                if (c == 0x01)
                {
                        lsh_cursor_home();
                        continue;
                }

                if (c == 0x05)
                {
                        lsh_cursor_end();
                        continue;
                }

                if (c >= 0x20 && c < 0x7f)
                {
                        lsh_insert(c);
                        continue;
                }
        }
}

char **lsh_split_line(char *line)
{
        static char *args[LSH_MAX_ARGS];
        int position = 0;
        char *token;

        token = strtok(line, " \t\r\n\a");
        while (token != NULL && position < LSH_MAX_ARGS - 1)
        {
                args[position++] = token;
                token = strtok(NULL, " \t\r\n\a");
        }
        args[position] = NULL;
        return args;
}

static int lsh_execute_list(char *line)
{
        char seg[LSH_MAX_LINE];
        int status = 1;
        char *p = line;

        while (1)
        {
                char *semi = p;
                int len;

                while (*semi && *semi != ';')
                        semi++;
                len = (int)(semi - p);
                if (len >= LSH_MAX_LINE)
                        len = LSH_MAX_LINE - 1;
                memcpy(seg, p, len);
                seg[len] = '\0';

                {
                        char **args = lsh_split_line(seg);
                        status = lsh_execute(args);
                }

                if (!status)
                        return 0;

                if (*semi == '\0')
                        break;
                p = semi + 1;
        }

        return status;
}

void lsh_loop(void)
{
        char *line;
        int status;

        do
        {
                line = lsh_read_line();
                status = lsh_execute_list(line);
        } while (status);
}

int main(int argc, char **argv)
{
        lsh_loop();
        return 0;
}