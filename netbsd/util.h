#define FMT_SCALED_STRSIZE      7       /* minus sign, 4 digits, suffix, null byte */
int     	fmt_scaled(long long number, char *result);
long long	strtonum(const char *, long long, long long, const char **);
