// Where this machine is and how it writes the time. See place.blood for the words this answers with.
#include <langinfo.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// "Europe/Amsterdam", from TZ or from the link that the system keeps to its zone's file. Else nothing.
static void zone_name(char *name, size_t room) {
    const char *own = getenv("TZ");
    if (own) {
        snprintf(name, room, "%s", *own ? own + (*own == ':') : "UTC");
        return;
    }
    char *path = realpath("/etc/localtime", NULL);
    const char *mark = path ? strstr(path, "zoneinfo/") : NULL;
    if (mark) snprintf(name, room, "%s", mark + strlen("zoneinfo/"));
    free(path);
    if (mark) return;
    FILE *file = fopen("/etc/timezone", "r");
    if (!file) return;
    if (!fgets(name, (int)room, file)) *name = 0;
    name[strcspn(name, " \t\r\n")] = 0;
    fclose(file);
}

uint64_t orlok_place(uint8_t *out, uint64_t room) {
    char zone[128] = "";
    zone_name(zone, sizeof zone);
    time_t now = time(NULL);
    struct tm here;
    tzset();
    localtime_r(&now, &here);
    int whole_day = 1, first = 1, least = 4;
    locale_t locale = newlocale(LC_TIME_MASK, "", (locale_t)0);
    if (locale) {
        const char *clock = nl_langinfo_l(T_FMT, locale);
        whole_day = !strstr(clock, "%r") && !strstr(clock, "%p") && !strstr(clock, "%P") && !strstr(clock, "%I") && !strstr(clock, "%l");
#ifdef __GLIBC__
        // The number of a Sunday or a Monday in 1997, from which the first weekday is counted.
        intptr_t from = (intptr_t)nl_langinfo_l(_NL_TIME_WEEK_1STDAY, locale);
        first = ((int32_t)from == 19971130 ? 0 : 1) + *nl_langinfo_l(_NL_TIME_FIRST_WEEKDAY, locale) - 1;
        least = *nl_langinfo_l(_NL_TIME_WEEK_1STWEEK, locale);
#endif
        freelocale(locale);
    }
    char money[4] = "";
    locale_t trade = newlocale(LC_MONETARY_MASK, "", (locale_t)0);
    if (trade) {
        // "EUR ", and nothing at all in the plain C locale.
        snprintf(money, sizeof money, "%.3s", nl_langinfo_l(INT_CURR_SYMBOL, trade));
        freelocale(trade);
    }
    char point[8] = ".", between[8] = ",";
    int last = 3, others = 3;
    locale_t digits = newlocale(LC_NUMERIC_MASK, "", (locale_t)0);
    if (digits) {
        snprintf(point, sizeof point, "%s", nl_langinfo_l(RADIXCHAR, digits));
        const char *mark = nl_langinfo_l(THOUSEP, digits);
        // The plain C locale has no mark between thousands, and is what a machine has when nobody chose.
        if (*mark || strcmp(point, ".")) snprintf(between, sizeof between, "%s", mark);
#ifdef __GLIBC__
        const char *sizes = nl_langinfo_l(GROUPING, digits);
        if (sizes[0] > 0 && sizes[0] < 10) { last = sizes[0]; others = sizes[1] > 0 && sizes[1] < 10 ? sizes[1] : last; }
#endif
        freelocale(digits);
    }
    char text[256];
    int used = snprintf(text, sizeof text, "%s\t%ld\t%d\t%d\t%d\t%s\t%s\t%s\t%d\t%d", zone, here.tm_gmtoff / 60, whole_day, first % 7, least, money, point, between, last, others);
    if (used < 0 || (size_t)used >= sizeof text) return 0;
    if ((uint64_t)used <= room) memcpy(out, text, (size_t)used);
    return (uint64_t)used;
}
