#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#define ATT_FILE "attendance.txt"
#define MAX_STUDENTS 50
#define MAX_ENTRIES 10000
#define DAYS_KEEP 365

struct Student {
    int rollNo;
    char name[50];
    int present; // not used for persistence, kept for compatibility
};

struct Entry {
    int roll;
    char name[50];
    char date[11]; // "YYYY-MM-DD"
    int present; // 1 present, 0 absent
    time_t epoch;
};

static time_t date_to_epoch(const char *date) {
    struct tm tm = {0};
    if (sscanf(date, "%4d-%2d-%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday) >= 3) {
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        tm.tm_hour = 0; tm.tm_min = 0; tm.tm_sec = 0;
        return mktime(&tm);
    }
    return 0;
}

static void epoch_to_date(time_t e, char *buf, size_t sz) {
    struct tm *t = localtime(&e);
    strftime(buf, sz, "%Y-%m-%d", t);
}

static void today_str(char *buf, size_t sz) {
    time_t now = time(NULL);
    epoch_to_date(now, buf, sz);
}

// load entries but keep only last DAYS_KEEP days (prune older)
static int persist_load(struct Entry *entries, int max) {
    FILE *f = fopen(ATT_FILE, "r");
    if (!f) return 0;
    char line[512];
    int idx = 0;
    time_t now = time(NULL);
    while (idx < max && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *tok = strtok(line, "|");
        if (!tok) continue;
        entries[idx].roll = atoi(tok);

        tok = strtok(NULL, "|");
        if (!tok) continue;
        strncpy(entries[idx].name, tok, sizeof(entries[idx].name)-1);
        entries[idx].name[sizeof(entries[idx].name)-1] = '\0';

        tok = strtok(NULL, "|");
        if (!tok) continue;
        strncpy(entries[idx].date, tok, sizeof(entries[idx].date)-1);
        entries[idx].date[sizeof(entries[idx].date)-1] = '\0';

        tok = strtok(NULL, "|");
        if (!tok) continue;
        entries[idx].present = atoi(tok);

        entries[idx].epoch = date_to_epoch(entries[idx].date);
        double days = difftime(now, entries[idx].epoch) / (60.0 * 60.0 * 24.0);
        if (entries[idx].epoch == 0 || days > DAYS_KEEP) {
            // skip old/invalid entries (prune)
            continue;
        }
        idx++;
    }
    fclose(f);
    return idx;
}

// append single entry (do not rewrite file here)
static int persist_append(const struct Entry *e) {
    FILE *f = fopen(ATT_FILE, "a");
    if (!f) return 0;
    fprintf(f, "%d|%s|%s|%d\n", e->roll, e->name, e->date, e->present);
    fclose(f);
    return 1;
}

// rewrite file with given entries (useful after pruning)
static int persist_rewrite(const struct Entry *entries, int n) {
    FILE *f = fopen(ATT_FILE, "w");
    if (!f) return 0;
    for (int i = 0; i < n; ++i) {
        fprintf(f, "%d|%s|%s|%d\n", entries[i].roll, entries[i].name, entries[i].date, entries[i].present);
    }
    fclose(f);
    return 1;
}

int main() {
    struct Student students[MAX_STUDENTS];
    struct Entry entries[MAX_ENTRIES];
    int n = 0, choice, i, searchRoll;
    int entry_count = 0;

    // load persisted entries (pruned to last year)
    entry_count = persist_load(entries, MAX_ENTRIES);
    if (entry_count > 0) printf("Loaded %d attendance entries (last %d days).\n", entry_count, DAYS_KEEP);

    do {
        printf("\nAttendance Menu:\n1. Add Student\n2. Mark Attendance (Present/Absent)\n3. Display Attendance for a Date\n4. View Student Summary (last year)\n5. Prune Old Entries (manual)\n6. Exit\n");
        printf("Enter choice: ");
        if (scanf("%d", &choice) != 1) { while (getchar() != '\n'); continue; }

        switch(choice) {
            case 1:
                if (n >= MAX_STUDENTS) { printf("Student list full.\n"); break; }
                printf("Enter Roll No: ");
                if (scanf("%d", &students[n].rollNo) != 1) { while (getchar() != '\n'); break; }
                printf("Enter Name: ");
                if (scanf(" %49[^\n]", students[n].name) != 1) students[n].name[0] = '\0';
                students[n].present = 0;
                n++;
                break;

            case 2: {
                printf("Enter Roll No to mark: ");
                if (scanf("%d", &searchRoll) != 1) { while (getchar() != '\n'); break; }
                int idx = -1;
                for (i = 0; i < n; i++) if (students[i].rollNo == searchRoll) { idx = i; break; }
                if (idx == -1) {
                    // allow quick add
                    printf("Student not found. Enter name to add: ");
                    char nm[50];
                    scanf(" %49[^\n]", nm);
                    if (n < MAX_STUDENTS) {
                        students[n].rollNo = searchRoll;
                        strncpy(students[n].name, nm, sizeof(students[n].name)-1);
                        students[n].present = 0;
                        idx = n++;
                    } else {
                        printf("Student list full.\n");
                        break;
                    }
                }
                int status = -1;
                printf("Enter status (1 = Present, 0 = Absent): ");
                if (scanf("%d", &status) != 1) { while (getchar() != '\n'); break; }
                // date (press enter to use today)
                while (getchar() != '\n') {}
                char temp[32];
                printf("Enter date (YYYY-MM-DD) or press Enter for today: ");
                if (!fgets(temp, sizeof(temp), stdin)) temp[0] = '\0';
                temp[strcspn(temp, "\r\n")] = '\0';
                char datebuf[11];
                if (temp[0] == '\0') today_str(datebuf, sizeof(datebuf));
                else strncpy(datebuf, temp, sizeof(datebuf));

                // create entry and persist
                if (entry_count < MAX_ENTRIES) {
                    entries[entry_count].roll = students[idx].rollNo;
                    strncpy(entries[entry_count].name, students[idx].name, sizeof(entries[entry_count].name)-1);
                    entries[entry_count].name[sizeof(entries[entry_count].name)-1] = '\0';
                    strncpy(entries[entry_count].date, datebuf, sizeof(entries[entry_count].date)-1);
                    entries[entry_count].date[sizeof(entries[entry_count].date)-1] = '\0';
                    entries[entry_count].present = status ? 1 : 0;
                    entries[entry_count].epoch = date_to_epoch(entries[entry_count].date);
                    if (!persist_append(&entries[entry_count])) {
                        printf("Warning: failed to persist entry to disk.\n");
                    } else {
                        entry_count++;
                        printf("Attendance recorded for %s on %s (%s).\n",
                            students[idx].name, datebuf, status ? "Present" : "Absent");
                    }
                } else {
                    printf("Entry store full.\n");
                }
                break;
            }

            case 3: {
                while (getchar() != '\n') {}
                char qdate[11];
                printf("Enter date (YYYY-MM-DD) or press Enter for today: ");
                if (!fgets(qdate, sizeof(qdate), stdin)) qdate[0] = '\0';
                qdate[strcspn(qdate, "\r\n")] = '\0';
                if (qdate[0] == '\0') today_str(qdate, sizeof(qdate));
                printf("Attendance for %s:\n", qdate);
                int found = 0;
                for (i = 0; i < entry_count; i++) {
                    if (strcmp(entries[i].date, qdate) == 0) {
                        printf("Roll: %d, Name: %s, Status: %s\n", entries[i].roll, entries[i].name, entries[i].present ? "Present" : "Absent");
                        found = 1;
                    }
                }
                if (!found) printf("No records for this date.\n");
                break;
            }

            case 4: {
                printf("Enter Roll No to view summary: ");
                if (scanf("%d", &searchRoll) != 1) { while (getchar() != '\n'); break; }
                int total = 0, pres = 0;
                for (i = 0; i < entry_count; i++) {
                    if (entries[i].roll == searchRoll) {
                        total++;
                        pres += entries[i].present;
                    }
                }
                if (total == 0) printf("No records for roll %d in last %d days.\n", searchRoll, DAYS_KEEP);
                else printf("Summary for roll %d: %d days recorded, %d present, %.2f%% attendance (last %d days)\n",
                          searchRoll, total, pres, (pres * 100.0f) / total, DAYS_KEEP);
                break;
            }

            case 5: {
                // prune old entries and rewrite file
                int out = 0;
                time_t now = time(NULL);
                for (i = 0; i < entry_count; i++) {
                    double days = difftime(now, entries[i].epoch) / (60.0 * 60.0 * 24.0);
                    if (entries[i].epoch != 0 && days <= DAYS_KEEP) {
                        entries[out++] = entries[i];
                    }
                }
                entry_count = out;
                if (!persist_rewrite(entries, entry_count)) printf("Failed to rewrite file.\n");
                else printf("Pruned old entries. %d entries remain.\n", entry_count);
                break;
            }

            case 6:
                break;

            default:
                printf("Invalid choice.\n");
                break;
        }
    } while(choice != 6);

    return 0;
}
