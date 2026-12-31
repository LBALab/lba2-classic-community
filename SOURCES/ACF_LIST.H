#ifndef ACF_LIST_H
#define ACF_LIST_H

/* The next name of the movie list, entry RESS_ACFLIST of RESS.HQR: names
   separated by line ends. `*pos` moves on behind the name. Returns 0 at the end of
   the list.

   The entry has no zero behind it, and the memory there is as LoadMalloc_HQR
   allocated it: nothing at or past `end` is read. A name longer than `size` holds
   is cut, not written past it.

   Self-contained (no engine headers) so the host test shares it with
   PLAYACF.CPP. */
static inline char *AcfList_Next(const char **pos, const char *end,
                                 char *name, int size) {
    const char *p = *pos;
    int len = 0;

    while (p < end && (unsigned char)*p <= 32) /* saute cr/lf espace */
        p++;

    if (p >= end) {
        *pos = end;
        return 0L;
    }

    for (; p < end && (unsigned char)*p > 32; p++) {
        if (len < size - 1)
            name[len++] = *p;
    }

    name[len] = 0;
    *pos = p;
    return name;
}

#endif /* ACF_LIST_H */
