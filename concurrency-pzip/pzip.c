#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>

const int CHUNK_SIZE = 1024000;
typedef struct {
    char *data;
    int len;
} task_t;

task_t *tasks = NULL;
char **ans = NULL;
int total = 0;
int next = 0;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void record_data(int chunk_number, char *data, int len);

void *worker(void *arg) {
    while (1) {
        pthread_mutex_lock(&lock);
        int mine = next++;
        pthread_mutex_unlock(&lock);
        if (mine >= total)
            break;

        record_data(mine, tasks[mine].data, tasks[mine].len);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc < 2)
    {
        printf("wzip: file1 [file2 ...]\n");
        exit(1);
    }

    for (int i = 1; i < argc; i++)
    {
        int fp = open(argv[i], O_RDONLY);
        if (fp == -1) {
            printf("wzip: cannot open file\n");
            exit(1);
        }
        struct stat st;
        if (fstat(fp, &st) < 0) {
            exit(1);
        }
        int size = st.st_size;
        if (size == 0) {
            close(fp);
            continue;
        }
        char *base = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fp, 0);
        if (base == MAP_FAILED) {
            exit(1);
        }
        close(fp);
        int chunks_no = (size + CHUNK_SIZE - 1) / CHUNK_SIZE;
        tasks = realloc(tasks, (total + chunks_no) * sizeof(task_t));
        for (int i = 0; i < chunks_no; i++) {
            int start = i * CHUNK_SIZE;
            int len = size - start;
            if (len > CHUNK_SIZE) 
                len = CHUNK_SIZE;
            tasks[total].data = base + start;
            tasks[total].len = len;
            total++;
        }
    }
    ans = calloc(total, sizeof(char *));

    int nthreads = get_nprocs();
    if (nthreads > total) nthreads = total;
    pthread_t threads[nthreads];
    for (int t = 0; t < nthreads; t++)
        pthread_create(&threads[t], NULL, worker, NULL);

    for (int t = 0; t < nthreads; t++)
        pthread_join(threads[t], NULL);

    for (int i = 0; i < total; i++)
        printf("%s\n", ans[i]);

    exit(0);
}

void record_data(int chunk_number, char *data, int len) {
    char last_char;
    int cnt = 0;
    for (int i = 0; i < len; i++) {
        if (cnt == 0) {
            last_char = data[i];
            cnt = 1;
        } else if (data[i] == last_char) {
            cnt++;
        } else {
            char cur[3] = {cnt + '0', last_char, '\0'};
            if (!ans[chunk_number]) {
                ans[chunk_number] = strdup(cur);
            }
            else {
                char *result = malloc(strlen(cur) + strlen(ans[chunk_number]) + 1);
                strcpy(result, ans[chunk_number]);
                strcat(result, cur);
                ans[chunk_number] = result;
            }
            last_char = data[i];
            cnt = 1;
        }
    }
    if (islower(last_char)) {
        char cur[3] = {cnt + '0', last_char, '\0'};
        if (!ans[chunk_number]) {
            ans[chunk_number] = strdup(cur);
        }
        char *result = malloc(strlen(cur) + strlen(ans[chunk_number]) + 1);
        strcpy(result, ans[chunk_number]);
        strcat(result, cur);
        ans[chunk_number] = result;
    }
}