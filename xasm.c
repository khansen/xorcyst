/*
 * $Id: xasm.c,v 1.22 2007/11/11 22:35:22 khansen Exp $
 * $Log: xasm.c,v $
 * Revision 1.22  2007/11/11 22:35:22  khansen
 * compile on mac
 *
 * Revision 1.21  2007/08/19 11:18:56  khansen
 * --case-insensitive option
 *
 * Revision 1.20  2007/08/12 18:58:12  khansen
 * ability to generate pure 6502 binary (--pure-binary switch)
 *
 * Revision 1.19  2007/08/11 01:24:36  khansen
 * includepaths support (-I option)
 *
 * Revision 1.18  2007/08/10 20:21:02  khansen
 * *** empty log message ***
 *
 * Revision 1.17  2007/08/07 22:42:53  khansen
 * version
 *
 * Revision 1.16  2007/07/22 14:49:40  khansen
 * don't crash in change_extension()
 *
 * Revision 1.15  2007/07/22 13:33:26  khansen
 * convert tabs to whitespaces
 *
 * Revision 1.14  2005/01/09 11:19:23  kenth
 * xorcyst 1.4.5
 *
 * Revision 1.13  2005/01/05 09:37:32  kenth
 * xorcyst 1.4.4
 *
 * Revision 1.12  2005/01/05 01:52:13  kenth
 * xorcyst 1.4.3
 *
 * Revision 1.11  2005/01/04 21:35:10  kenth
 * return error code from main() when error count > 0
 *
 * Revision 1.10  2004/12/29 21:43:50  kenth
 * xorcyst 1.4.2
 *
 * Revision 1.9  2004/12/25 02:23:19  kenth
 * xorcyst 1.4.1
 *
 * Revision 1.8  2004/12/19 19:58:46  kenth
 * xorcyst 1.4.0
 *
 * Revision 1.7  2004/12/18 17:01:21  kenth
 * --debug switch, multiple verbose levels
 *
 * Revision 1.6  2004/12/16 13:20:35  kenth
 * xorcyst 1.3.5
 *
 * Revision 1.5  2004/12/14 01:50:12  kenth
 * xorcyst 1.3.0
 *
 * Revision 1.4  2004/12/11 02:06:27  kenth
 * xorcyst 1.2.0
 *
 * Revision 1.3  2004/12/06 04:53:02  kenth
 * xorcyst 1.1.0
 *
 * Revision 1.2  2004/06/30 23:37:54  kenth
 * replaced argp with something else
 *
 * Revision 1.1  2004/06/30 07:56:02  kenth
 * Initial revision
 *
 */

/**
 *    (C) 2004 Kent Hansen
 *
 *    The XORcyst is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    The XORcyst is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with The XORcyst; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/**
 * The main program.
 */

#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include "getopt.h"
#include "astnode.h"
#include "astproc.h"
#include "ir/frontend.h"
#include "symtab.h"
#include "listing.h"
#include "xasm.h"
#include "dependencies.h"
#include "source_model.h"
#include "output_file.h"
#include "version.h"

/*---------------------------------------------------------------------------*/

/* Parser stuff we need. */
int yyparse(void);
extern int yydebug;
extern int yynerrs;

/* Scanner stuff we need. */
int yybegin(const char *, int, int);

/* Other. */
astnode *root_node;
static symtab *symbol_table;
char *xasm_path;

/*---------------------------------------------------------------------------*/
/* Argument parsing stuff. */

static char program_version[] = "xasm " XORCYST_VERSION;

/* Argument variables set by arg parser. */
xasm_arguments xasm_args;

/* Long options for getopt_long(). */
static struct option long_options[] = {
  { "define",   required_argument, 0, 'D' },
  { "dependency-manifest", required_argument, 0, 0 },
  { "source-model", required_argument, 0, 0 },
  { "source-model-profile", required_argument, 0, 0 },
  { "source-model-diagnostics", required_argument, 0, 0 },
  { "include-path", required_argument, 0, 'I' },
  { "output",   required_argument, 0, 'o' },
  { "listing",  required_argument, 0, 'L' },
  { "lst",      required_argument, 0, 'L' },
  { "listing-format", required_argument, 0, 0 },
  { "xref", required_argument, 0, 0 },
  { "xref-format", required_argument, 0, 0 },
  { "xref-data", required_argument, 0, 0 },
  { "xref-instructions", required_argument, 0, 0 },
  { "instruction-records-output", required_argument, 0, 0 },
  { "fceux-nl-rom-prefix", required_argument, 0, 0 },
  { "fceux-nl-ram-output", required_argument, 0, 0 },
  { "fceux-nl-mirror-16k", no_argument, 0, 0 },
  { "xref-include-owner", required_argument, 0, 0 },
  { "xref-include-locals", required_argument, 0, 0 },
  { "xref-include-anon", required_argument, 0, 0 },
  { "audit-raw-addresses", no_argument, 0, 0 },
  { "audit-level", required_argument, 0, 0 },
  { "audit-rom-range", required_argument, 0, 0 },
  { "audit-output-format", required_argument, 0, 0 },
  { "compare", required_argument, 0, 0 },
  { "compare-offset", required_argument, 0, 0 },
  { "compare-length", required_argument, 0, 0 },
  { "compare-max-mismatches", required_argument, 0, 0 },
  { "compare-format", required_argument, 0, 0 },
  { "compare-cpu-base", required_argument, 0, 0 },
  { "quiet",    no_argument, 0, 'q' },
  { "silent",   no_argument, 0, 's' },
  { "verbose",  no_argument, 0, 'v' },
  { "debug",    no_argument, 0, 'g' },
  { "help", no_argument, 0, 0 },
  { "usage",    no_argument, 0, 0 },
  { "version",  no_argument, 0, 'V' },
  { "swap-parens", no_argument, 0, 0 },
  { "pure-binary", no_argument, 0, 0 },
  { "case-insensitive", no_argument, 0, 0 },
  { "no-warn",  no_argument, 0, 0 },
  { "warn-unused-equ", no_argument, 0, 0 },
  { "Werror", required_argument, 0, 0 },
  { "Wno-unused-equ", no_argument, 0, 0 },
  { "xref-summary", no_argument, 0, 0 },
  { "xref-summary-output", required_argument, 0, 0 },
  { "xref-summary-format", required_argument, 0, 0 },
  { "xref-summary-kind", required_argument, 0, 0 },
  { "xref-summary-limit", required_argument, 0, 0 },
  { "xref-summary-top-referrers", required_argument, 0, 0 },
  { "xref-summary-nearby-window", required_argument, 0, 0 },
  { "xref-summary-include", required_argument, 0, 0 },
  { "xref-summary-exclude", required_argument, 0, 0 },
  { "analyze-index-patterns", no_argument, 0, 0 },
  { "index-patterns-output", required_argument, 0, 0 },
  { "index-patterns-format", required_argument, 0, 0 },
  { "index-patterns-split-pairs", required_argument, 0, 0 },
  { "data-consumers", no_argument, 0, 0 },
  { "data-consumers-output", required_argument, 0, 0 },
  { "data-consumers-format", required_argument, 0, 0 },
  { "analyze-data-coverage", no_argument, 0, 0 },
  { "data-coverage-output", required_argument, 0, 0 },
  { "data-coverage-format", required_argument, 0, 0 },
  { "include-locals", required_argument, 0, 0 },
  { "include-anon", required_argument, 0, 0 },
  { "include-overlaps", required_argument, 0, 0 },
  { 0 }
};

/* Prints usage message and exits. */
static void usage()
{
    printf("\
Usage: xasm [-gqsvV] [-D IDENT[=VALUE]] [--define=IDENT]\n\
            [-o FILE] [--output=FILE] [--pure-binary]\n\
            [--include-path=DIR] [-I DIR] [--swap-parens]\n\
            [--case-insensitive] [--listing=FILE]\n\
            [--listing-format=text|json|ndjson]\n\
            [--xref=FILE] [--xref-format=text|csv|json]\n\
            [--xref-data=true|false]\n\
            [--xref-instructions=true|false]\n\
            [--instruction-records-output=FILE]\n\
            [--fceux-nl-rom-prefix=PREFIX] [--fceux-nl-ram-output=FILE]\n\
            [--fceux-nl-mirror-16k]\n\
            [--source-model=FILE] [--source-model-profile=asm-edit-v1]\n\
            [--source-model-diagnostics=FILE]\n\
            [--dependency-manifest=FILE]\n\
            [--xref-include-owner=true|false]\n\
            [--xref-include-locals=true|false]\n\
            [--xref-include-anon=true|false]\n\
            [--xref-summary] [--xref-summary-output=FILE]\n\
            [--xref-summary-format=json|ndjson|text]\n\
            [--xref-summary-kind=callable|jump_target|data|all]\n\
            [--xref-summary-limit=N] [--xref-summary-top-referrers=N]\n\
            [--xref-summary-nearby-window=BYTES]\n\
            [--xref-summary-include=REGEX]\n\
            [--xref-summary-exclude=REGEX]\n\
            [--analyze-index-patterns] [--index-patterns-output=FILE]\n\
            [--index-patterns-format=json|ndjson|text]\n\
            [--index-patterns-split-pairs=LO:HI,...]\n\
            [--data-consumers] [--data-consumers-output=FILE]\n\
            [--data-consumers-format=json|ndjson|text]\n\
            [--analyze-data-coverage] [--data-coverage-output=FILE]\n\
            [--data-coverage-format=json|ndjson|text]\n\
            [--include-locals=true|false] [--include-anon=true|false]\n\
            [--include-overlaps=true|false]\n\
            [--audit-raw-addresses] [--audit-level=warn|error]\n\
            [--audit-rom-range=LO-HI] [--audit-output-format=text|json]\n\
            [--compare=FILE] [--compare-format=text|json]\n\
            [--compare-offset=N] [--compare-length=N]\n\
            [--compare-max-mismatches=N] [--compare-cpu-base=ADDR]\n\
            [--warn-unused-equ] [--Werror=unused-equ] [--Wno-unused-equ]\n\
            [--no-warn] [--verbose] [--quiet] [--silent] \n\
            [--debug] [--help] [--usage] [--version]\n\
            FILE\n\
");
    exit(0);
}

/* Prints help message and exits. */
static void help()
{
    printf("\
Usage: xasm [OPTION...] FILE\n\
The XORcyst Assembler -- it kicks the 6502's ass\n\
\n\
-D, --define=IDENT[=VALUE] Define IDENT\n\
-I, --include-path=DIR     Specify a search path for include files\n\
-o, --output=FILE          Output to FILE instead of standard output\n\
    --listing=FILE         Generate listing file\n\
    --listing-format=FMT   Listing format: text|json|ndjson\n\
    --xref=FILE            Generate cross-reference output\n\
    --xref-format=FMT      Xref format: text|csv|json\n\
    --xref-data=BOOL       Extend JSON xref with data read/write edges\n\
    --xref-instructions=BOOL\n\
                            Include versioned instruction/operand records\n\
    --instruction-records-output=FILE\n\
                            Separate instruction JSON (requires dependency manifest)\n\
    --fceux-nl-rom-prefix=PREFIX\n\
                            Write FCEUX .nl labels for resolved addresses\n\
                            >= $8000 to PREFIX<bank>.nl, one file per\n\
                            16KB page of the raw PRG image (hex bank\n\
                            number, starting at 0)\n\
    --fceux-nl-ram-output=FILE\n\
                            FCEUX .nl labels for resolved addresses < $8000\n\
    --fceux-nl-mirror-16k  Name both CPU windows of a 16KB NROM image\n\
                            ($8000-$BFFF and $C000-$FFFF;\n\
                            requires exactly 16384 PRG bytes)\n\
    --source-model=FILE    Lossless source model (requires pure binary)\n\
    --source-model-profile=asm-edit-v1\n\
                            Explicit capability profile (default asm-edit-v1)\n\
    --source-model-diagnostics=FILE\n\
                            Separate non-certified repair model on failure\n\
    --dependency-manifest=FILE\n\
                            Snapshot/hash consumed inputs (pure binary)\n\
    --xref-include-locals=BOOL\n\
                            Include local labels in xref (default false)\n\
    --xref-include-anon=BOOL\n\
                            Include anonymous labels in xref (default false)\n\
    --xref-summary         Generate cross-reference summary\n\
    --xref-summary-output=FILE\n\
                            Write summary to FILE (default stdout)\n\
    --xref-summary-format=FMT\n\
                            Summary format: json|ndjson|text (default json)\n\
    --xref-summary-kind=KIND\n\
                            Filter: callable|jump_target|data|all (default all)\n\
    --xref-summary-limit=N Entries per section (default 25)\n\
    --xref-summary-top-referrers=N\n\
                            Top referrers per entry (default 5)\n\
    --xref-summary-nearby-window=BYTES\n\
                            Nearby symbol window (default 128)\n\
    --xref-summary-include=REGEX\n\
                            Include symbols matching regex\n\
    --xref-summary-exclude=REGEX\n\
                            Exclude symbols matching regex\n\
    --analyze-index-patterns\n\
                            Analyze indexed direct table accesses\n\
    --index-patterns-output=FILE\n\
                            Write index-pattern analysis to FILE (default stdout)\n\
    --index-patterns-format=FMT\n\
                            Index-pattern format: json|ndjson|text (default json)\n\
    --index-patterns-split-pairs=PAIRS\n\
                            Split-table suffix pairs, e.g. Lo:Hi,_lo:_hi\n\
    --data-consumers\n\
                            Aggregate direct data consumers by symbol span\n\
    --data-consumers-output=FILE\n\
                            Write data-consumer analysis to FILE (default stdout)\n\
    --data-consumers-format=FMT\n\
                            Data-consumer format: json|ndjson|text (default json)\n\
    --analyze-data-coverage\n\
                            Report span coverage metrics only\n\
    --data-coverage-output=FILE\n\
                            Write data-coverage analysis to FILE (default stdout)\n\
    --data-coverage-format=FMT\n\
                            Data-coverage format: json|ndjson|text (default json)\n\
    --include-locals=BOOL  Include local labels (default false)\n\
    --include-anon=BOOL    Include anonymous labels (default false)\n\
    --include-overlaps=BOOL Include overlap symbols in span analyses (default false)\n\
    --audit-raw-addresses   Enable raw-address audit diagnostics\n\
    --audit-level=LVL       Audit severity level: warn|error\n\
    --audit-rom-range=RNG   Audit ROM range, e.g. $C000-$FFFF\n\
    --audit-output-format=FMT\n\
                            Audit output format: text|json\n\
    --compare=FILE         Compare assembled output with FILE\n\
    --compare-offset=N     Compare start offset in bytes (default 0)\n\
    --compare-length=N     Compare byte count (default auto)\n\
    --compare-max-mismatches=N\n\
                            Maximum mismatches reported (default 1)\n\
    --compare-format=FMT   Compare output format: text|json\n\
    --compare-cpu-base=ADDR\n\
                            Fallback CPU base address (e.g. $C000)\n\
    --warn-unused-equ      Warn on unused EQU symbols (W0201)\n\
    --Werror=unused-equ    Promote unused EQU warnings to errors\n\
    --Wno-unused-equ       Disable unused EQU warnings\n\
    --pure-binary          Output pure 6502 binary\n\
    --swap-parens          Use ( ) instead of [ ] for indirection\n\
    --case-insensitive     Case-insensitive identifiers\n\
    --no-warn              Suppress warnings\n\
-q, -s, --quiet, --silent  Don't produce any output\n\
-v, --verbose              Produce verbose output\n\
-g, --debug                Retain file locations\n\
    --help                 Give this help list\n\
    --usage                Give a short usage message\n\
-V, --version              Print program version\n\
\n\
Mandatory or optional arguments to long options are also mandatory or optional\n\
for any corresponding short options.\n\
\n\
Report bugs to <kentmhan@gmail.com>.\n\
");
    exit(0);
}

/* Prints version and exits. */
static void version()
{
    printf("%s\n", program_version);
    exit(0);
}

static void cli_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "error: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(2);
}

static int parse_long_value(const char *s, long *out)
{
    char *endptr;
    long v;
    if (s == NULL || out == NULL || *s == '\0') {
        return 0;
    }
    if (s[0] == '$') {
        v = strtol(s + 1, &endptr, 16);
    } else {
        v = strtol(s, &endptr, 0);
    }
    if (*endptr != '\0') {
        return 0;
    }
    *out = v;
    return 1;
}

static int parse_listing_format_value(const char *value, listing_format *out)
{
    if (strcmp(value, "text") == 0) {
        *out = LISTING_FORMAT_TEXT;
        return 1;
    }
    if (strcmp(value, "json") == 0) {
        *out = LISTING_FORMAT_JSON;
        return 1;
    }
    if (strcmp(value, "ndjson") == 0) {
        *out = LISTING_FORMAT_NDJSON;
        return 1;
    }
    return 0;
}

static int parse_compare_format_value(const char *value, compare_format *out)
{
    if (strcmp(value, "text") == 0) {
        *out = COMPARE_FORMAT_TEXT;
        return 1;
    }
    if (strcmp(value, "json") == 0) {
        *out = COMPARE_FORMAT_JSON;
        return 1;
    }
    return 0;
}

static int parse_xref_format_value(const char *value, xref_format *out)
{
    if (strcmp(value, "json") == 0) {
        *out = XREF_FORMAT_JSON;
        return 1;
    }
    if (strcmp(value, "text") == 0) {
        *out = XREF_FORMAT_TEXT;
        return 1;
    }
    if (strcmp(value, "csv") == 0) {
        *out = XREF_FORMAT_CSV;
        return 1;
    }
    return 0;
}

static int parse_bool_value(const char *value, int *out)
{
    if (strcmp(value, "true") == 0) {
        *out = 1;
        return 1;
    }
    if (strcmp(value, "false") == 0) {
        *out = 0;
        return 1;
    }
    return 0;
}

static int parse_audit_level_value(const char *value, int *out_level_error)
{
    if (strcmp(value, "warn") == 0) {
        *out_level_error = 0;
        return 1;
    }
    if (strcmp(value, "error") == 0) {
        *out_level_error = 1;
        return 1;
    }
    return 0;
}

static int parse_audit_output_value(const char *value, int *out_json)
{
    if (strcmp(value, "text") == 0) {
        *out_json = 0;
        return 1;
    }
    if (strcmp(value, "json") == 0) {
        *out_json = 1;
        return 1;
    }
    return 0;
}

static int parse_audit_rom_range_value(const char *value, long *out_lo, long *out_hi)
{
    const char *dash;
    char lo_buf[64];
    char hi_buf[64];
    long lo;
    long hi;
    int lo_len;
    int hi_len;

    if (value == NULL || out_lo == NULL || out_hi == NULL) {
        return 0;
    }

    dash = strchr(value, '-');
    if (dash == NULL || dash == value || *(dash + 1) == '\0') {
        return 0;
    }
    lo_len = (int)(dash - value);
    hi_len = (int)strlen(dash + 1);
    if (lo_len <= 0 || hi_len <= 0 || lo_len >= (int)sizeof(lo_buf) || hi_len >= (int)sizeof(hi_buf)) {
        return 0;
    }
    memcpy(lo_buf, value, (size_t)lo_len);
    lo_buf[lo_len] = '\0';
    memcpy(hi_buf, dash + 1, (size_t)hi_len);
    hi_buf[hi_len] = '\0';

    if (!parse_long_value(lo_buf, &lo) || !parse_long_value(hi_buf, &hi)) {
        return 0;
    }
    if (lo < 0 || hi < 0 || hi < lo) {
        return 0;
    }
    *out_lo = lo;
    *out_hi = hi;
    return 1;
}

static int parse_xref_summary_format_value(const char *value, xref_summary_format *out)
{
    if (strcmp(value, "json") == 0) {
        *out = XREF_SUMMARY_FORMAT_JSON;
        return 1;
    }
    if (strcmp(value, "ndjson") == 0) {
        *out = XREF_SUMMARY_FORMAT_NDJSON;
        return 1;
    }
    if (strcmp(value, "text") == 0) {
        *out = XREF_SUMMARY_FORMAT_TEXT;
        return 1;
    }
    return 0;
}

static int parse_xref_summary_kind_value(const char *value)
{
    return (strcmp(value, "all") == 0
         || strcmp(value, "callable") == 0
         || strcmp(value, "jump_target") == 0
         || strcmp(value, "data") == 0);
}

static int parse_index_patterns_format_value(const char *value, index_patterns_format *out)
{
    if (strcmp(value, "json") == 0) {
        *out = INDEX_PATTERNS_FORMAT_JSON;
        return 1;
    }
    if (strcmp(value, "ndjson") == 0) {
        *out = INDEX_PATTERNS_FORMAT_NDJSON;
        return 1;
    }
    if (strcmp(value, "text") == 0) {
        *out = INDEX_PATTERNS_FORMAT_TEXT;
        return 1;
    }
    return 0;
}

static int parse_data_consumers_format_value(const char *value, data_consumers_format *out)
{
    if (strcmp(value, "json") == 0) {
        *out = DATA_CONSUMERS_FORMAT_JSON;
        return 1;
    }
    if (strcmp(value, "ndjson") == 0) {
        *out = DATA_CONSUMERS_FORMAT_NDJSON;
        return 1;
    }
    if (strcmp(value, "text") == 0) {
        *out = DATA_CONSUMERS_FORMAT_TEXT;
        return 1;
    }
    return 0;
}

static int parse_data_coverage_format_value(const char *value, data_coverage_format *out)
{
    if (strcmp(value, "json") == 0) {
        *out = DATA_COVERAGE_FORMAT_JSON;
        return 1;
    }
    if (strcmp(value, "ndjson") == 0) {
        *out = DATA_COVERAGE_FORMAT_NDJSON;
        return 1;
    }
    if (strcmp(value, "text") == 0) {
        *out = DATA_COVERAGE_FORMAT_TEXT;
        return 1;
    }
    return 0;
}

static void warn_global(const char *code, const char *fmt, ...)
{
    va_list ap;
    if (xasm_args.no_warn) {
        return;
    }
    va_start(ap, fmt);
    fprintf(stderr, "warning %s: ", code);
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}

/**
 * Checks if a character is alpha (a-z, A-Z).
 */
static int __isalpha(char c)
{
    return ( ((c >= 'a') && (c <= 'z')) || ((c >= 'A') && (c <= 'Z')) );
}

/**
 * Checks if a character is alpha (a-z, A-Z) or numeric (0-9).
 */
static int __isalnum(char c)
{
    return ( __isalpha(c) || ((c >= '0') && (c <= '9')) );
}

/**
 * Checks that an identifier matches the regexp [a-zA-Z_][a-zA-Z0-9_]*
 * @param id Identifier to validate
 * @return 1 if OK, 0 otherwise
 */
static int validate_ident(char *id)
{
    int i;
    char c;
    c = id[0];
    if ( !__isalpha(c) && (c != '_') ) {
        return 0;
    }
    for (i=1; i<strlen(id); i++) {
        c = id[i];
        if ( !__isalnum(c) && (c != '_') ) {
            return 0;
        }
    }
    return 1;   /* OK */
}

/* Parses program arguments. */
static int
parse_arguments (int argc, char **argv)
{
    int key;
    /* getopt_long stores the option index here. */
    int index = 0;

    /* Set default values. */
    xasm_args.debug = 0;
    xasm_args.silent = 0;
    xasm_args.verbose = 0;
    xasm_args.swap_parens = 0;
    xasm_args.pure_binary = 0;
    xasm_args.case_insensitive = 0;
    xasm_args.no_warn = 0;
    xasm_args.warn_unused_equ = 0;
    xasm_args.werror_unused_equ = 0;
    xasm_args.audit_raw_addresses = 0;
    xasm_args.audit_level_error = 0;
    xasm_args.audit_output_json = 0;
    xasm_args.audit_rom_range_set = 0;
    xasm_args.audit_rom_lo = 0;
    xasm_args.audit_rom_hi = 0;
    xasm_args.input_file = NULL;
    xasm_args.dependency_manifest = NULL;
    xasm_args.output_file = NULL;
    xasm_args.include_paths = NULL;
    xasm_args.include_path_count = 0;
    xasm_args.listing_file = NULL;
    xasm_args.listing_format = LISTING_FORMAT_TEXT;
    xasm_args.listing_format_set = 0;
    xasm_args.compare_file = NULL;
    xasm_args.compare_offset = 0;
    xasm_args.compare_length = -1;
    xasm_args.compare_max_mismatches = 1;
    xasm_args.compare_format = COMPARE_FORMAT_TEXT;
    xasm_args.compare_cpu_base_set = 0;
    xasm_args.compare_cpu_base = 0;
    xasm_args.xref_file = NULL;
    xasm_args.xref_format = XREF_FORMAT_JSON;
    xasm_args.xref_data = 0;
    xasm_args.xref_instructions = 0;
    xasm_args.instruction_records_file = NULL;
    xasm_args.fceux_nl_rom_prefix = NULL;
    xasm_args.fceux_nl_ram_file = NULL;
    xasm_args.fceux_nl_mirror_16k = 0;
    xasm_args.xref_include_owner = 0;
    xasm_args.xref_include_locals = 0;
    xasm_args.xref_include_anon = 0;
    xasm_args.xref_summary = 0;
    xasm_args.xref_summary_output = NULL;
    xasm_args.xref_summary_format = XREF_SUMMARY_FORMAT_JSON;
    xasm_args.xref_summary_kind = "all";
    xasm_args.xref_summary_limit = 25;
    xasm_args.xref_summary_top_referrers = 5;
    xasm_args.xref_summary_nearby_window = 128;
    xasm_args.xref_summary_include = NULL;
    xasm_args.xref_summary_exclude = NULL;
    xasm_args.analyze_index_patterns = 0;
    xasm_args.index_patterns_output = NULL;
    xasm_args.index_patterns_format = INDEX_PATTERNS_FORMAT_JSON;
    xasm_args.index_patterns_split_pairs = NULL;
    xasm_args.data_consumers = 0;
    xasm_args.data_consumers_output = NULL;
    xasm_args.data_consumers_format = DATA_CONSUMERS_FORMAT_JSON;
    xasm_args.analyze_data_coverage = 0;
    xasm_args.data_coverage_output = NULL;
    xasm_args.data_coverage_format = DATA_COVERAGE_FORMAT_JSON;
    xasm_args.include_overlaps = 0;

    /* Parse options. */
    while ((key = getopt_long(argc, argv, "D:I:L:o:qsvV", long_options, &index)) != -1) {
        switch (key) {
            case 'L':
            xasm_args.listing_file = optarg;
            break;

            case 'g':
            xasm_args.debug = 1;
            break;

            case 'q': case 's':
            xasm_args.silent = 1;
            break;

            case 'v':
            xasm_args.verbose++;
            break;

            case 'o':
            xasm_args.output_file = optarg;
            break;

            case 'D': {
                xasm_args.command_line_definitions = 1;
                char *id;
                char *str;
                astnode *val;
                static location loc = { 0, 0, 0, 0, NULL };
                if (strchr(optarg, '=') != NULL) {
                    /* IDENT=VALUE */
                    id = strtok(optarg, "=");
                    str = strtok(NULL, "\0");
                    if (str) {
                        /* Parse the value */
                        if (str[0] == '\"') {
                            /* Assume string */
                            str = strtok(&str[1], "\"");
                            val = astnode_create_string(str ? str : "", loc);
                        } else {
                            /* Assume integer */
                            val = astnode_create_integer(strtol(str, NULL, 0), loc);
                        }
                    } else {
                        /* No value given -- use empty string */
                        val = astnode_create_string("", loc);
                    }
                } else {
                    id = optarg;
                    val = astnode_create_integer(0, loc);
                }
                if (val == NULL) {
                    fprintf(stderr, "error: out of memory creating command-line definition\n");
                    return 0;
                }
                if (validate_ident(id)) {
                    symtab_entry *e;
                    e = symtab_lookup(id);
                    if (e == NULL) {
                        if (symtab_enter(id, CONSTANT_SYMBOL, val, 0) == NULL) astnode_finalize(val);
                    } else {
                        /* Error, redefinition */
                        fprintf(stderr, "--ident: `%s' already defined\n", id);
                        astnode_finalize(val);
                    }
                } else {
                    /* Error, bad identifier */
                    fprintf(stderr, "--ident: `%s' is not a valid identifier\n", id);
                    astnode_finalize(val);
                }
            }
            break;

            case 'I': {
                char *p;
                int count = xasm_args.include_path_count + 1;
                xasm_args.include_paths = (char **)realloc(
                    xasm_args.include_paths, sizeof(const char *) * count);
                p = (char *)malloc(strlen(optarg) + 1);
                strcpy(p, optarg);
                xasm_args.include_paths[count-1] = p;
                xasm_args.include_path_count = count;
            }
            break;

            case 0:
            /* Use index to differentiate between options */
            if (strcmp(long_options[index].name, "source-model") == 0) {
                if (!*optarg) cli_error("--source-model requires a nonempty output path");
                xasm_args.source_model = optarg;
            } else if (strcmp(long_options[index].name, "source-model-profile") == 0) {
                if (strcmp(optarg, "asm-edit-v1")) cli_error("unsupported source-model profile");
                xasm_args.source_model_profile = optarg;
            } else if (strcmp(long_options[index].name, "source-model-diagnostics") == 0) {
                if (!*optarg) cli_error("--source-model-diagnostics requires a nonempty output path");
                xasm_args.source_model_diagnostics = optarg;
            } else if (strcmp(long_options[index].name, "dependency-manifest") == 0) {
                if (!optarg[0]) cli_error("--dependency-manifest requires a nonempty output path");
                xasm_args.dependency_manifest = optarg;
            } else if (strcmp(long_options[index].name, "usage") == 0) {
                usage();
            } else if (strcmp(long_options[index].name, "help") == 0) {
                help();
            } else if (strcmp(long_options[index].name, "swap-parens") == 0) {
                xasm_args.swap_parens = 1;
            } else if (strcmp(long_options[index].name, "pure-binary") == 0) {
                xasm_args.pure_binary = 1;
            } else if (strcmp(long_options[index].name, "case-insensitive") == 0) {
                xasm_args.case_insensitive = 1;
            } else if (strcmp(long_options[index].name, "no-warn") == 0) {
                xasm_args.no_warn = 1;
            } else if (strcmp(long_options[index].name, "warn-unused-equ") == 0) {
                xasm_args.warn_unused_equ = 1;
            } else if (strcmp(long_options[index].name, "Werror") == 0) {
                if (strcmp(optarg, "unused-equ") == 0) {
                    xasm_args.warn_unused_equ = 1;
                    xasm_args.werror_unused_equ = 1;
                } else {
                    cli_error("invalid value for --Werror: `%s' (expected unused-equ)", optarg);
                }
            } else if (strcmp(long_options[index].name, "Wno-unused-equ") == 0) {
                xasm_args.warn_unused_equ = 0;
                xasm_args.werror_unused_equ = 0;
            } else if (strcmp(long_options[index].name, "audit-raw-addresses") == 0) {
                xasm_args.audit_raw_addresses = 1;
            } else if (strcmp(long_options[index].name, "audit-level") == 0) {
                if (!parse_audit_level_value(optarg, &xasm_args.audit_level_error)) {
                    cli_error("invalid value for --audit-level: `%s' (expected warn|error)", optarg);
                }
            } else if (strcmp(long_options[index].name, "audit-rom-range") == 0) {
                if (!parse_audit_rom_range_value(optarg, &xasm_args.audit_rom_lo, &xasm_args.audit_rom_hi)) {
                    cli_error("invalid value for --audit-rom-range: `%s' (expected LO-HI)", optarg);
                }
                xasm_args.audit_rom_range_set = 1;
            } else if (strcmp(long_options[index].name, "audit-output-format") == 0) {
                if (!parse_audit_output_value(optarg, &xasm_args.audit_output_json)) {
                    cli_error("invalid value for --audit-output-format: `%s' (expected text|json)", optarg);
                }
            } else if (strcmp(long_options[index].name, "listing-format") == 0) {
                listing_format fmt;
                if (!parse_listing_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --listing-format: `%s' (expected text|json|ndjson)", optarg);
                }
                xasm_args.listing_format = fmt;
                xasm_args.listing_format_set = 1;
            } else if (strcmp(long_options[index].name, "xref") == 0) {
                xasm_args.xref_file = optarg;
            } else if (strcmp(long_options[index].name, "xref-format") == 0) {
                xref_format fmt;
                if (!parse_xref_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --xref-format: `%s' (expected text|csv|json)", optarg);
                }
                xasm_args.xref_format = fmt;
            } else if (strcmp(long_options[index].name, "xref-data") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_data)) {
                    cli_error("invalid value for --xref-data: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "xref-instructions") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_instructions)) {
                    cli_error("invalid value for --xref-instructions: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "instruction-records-output") == 0) {
                if (optarg[0] == '\0') cli_error("--instruction-records-output requires a nonempty filename");
                xasm_args.instruction_records_file = optarg;
            } else if (strcmp(long_options[index].name, "fceux-nl-rom-prefix") == 0) {
                if (optarg[0] == '\0') cli_error("--fceux-nl-rom-prefix requires a nonempty prefix");
                xasm_args.fceux_nl_rom_prefix = optarg;
            } else if (strcmp(long_options[index].name, "fceux-nl-ram-output") == 0) {
                if (optarg[0] == '\0') cli_error("--fceux-nl-ram-output requires a nonempty filename");
                xasm_args.fceux_nl_ram_file = optarg;
            } else if (strcmp(long_options[index].name, "fceux-nl-mirror-16k") == 0) {
                xasm_args.fceux_nl_mirror_16k = 1;
            } else if (strcmp(long_options[index].name, "xref-include-owner") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_include_owner)) {
                    cli_error("invalid value for --xref-include-owner: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "xref-include-locals") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_include_locals)) {
                    cli_error("invalid value for --xref-include-locals: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "xref-include-anon") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_include_anon)) {
                    cli_error("invalid value for --xref-include-anon: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "compare") == 0) {
                xasm_args.compare_file = optarg;
            } else if (strcmp(long_options[index].name, "compare-offset") == 0) {
                if (!parse_long_value(optarg, &xasm_args.compare_offset) || xasm_args.compare_offset < 0) {
                    cli_error("invalid value for --compare-offset: `%s' (must be >= 0)", optarg);
                }
            } else if (strcmp(long_options[index].name, "compare-length") == 0) {
                if (!parse_long_value(optarg, &xasm_args.compare_length) || xasm_args.compare_length < 0) {
                    cli_error("invalid value for --compare-length: `%s' (must be >= 0)", optarg);
                }
            } else if (strcmp(long_options[index].name, "compare-max-mismatches") == 0) {
                long max_mismatches;
                if (!parse_long_value(optarg, &max_mismatches) || max_mismatches <= 0) {
                    cli_error("invalid value for --compare-max-mismatches: `%s' (must be >= 1)", optarg);
                }
                xasm_args.compare_max_mismatches = (int)max_mismatches;
            } else if (strcmp(long_options[index].name, "compare-format") == 0) {
                compare_format fmt;
                if (!parse_compare_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --compare-format: `%s' (expected text|json)", optarg);
                }
                xasm_args.compare_format = fmt;
            } else if (strcmp(long_options[index].name, "compare-cpu-base") == 0) {
                long cpu_base;
                if (!parse_long_value(optarg, &cpu_base) || cpu_base < 0) {
                    cli_error("invalid value for --compare-cpu-base: `%s' (must be >= 0)", optarg);
                }
                xasm_args.compare_cpu_base_set = 1;
                xasm_args.compare_cpu_base = cpu_base;
            } else if (strcmp(long_options[index].name, "xref-summary") == 0) {
                xasm_args.xref_summary = 1;
            } else if (strcmp(long_options[index].name, "xref-summary-output") == 0) {
                xasm_args.xref_summary_output = optarg;
            } else if (strcmp(long_options[index].name, "xref-summary-format") == 0) {
                xref_summary_format fmt;
                if (!parse_xref_summary_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --xref-summary-format: `%s' (expected json|ndjson|text)", optarg);
                }
                xasm_args.xref_summary_format = fmt;
            } else if (strcmp(long_options[index].name, "xref-summary-kind") == 0) {
                if (!parse_xref_summary_kind_value(optarg)) {
                    cli_error("invalid value for --xref-summary-kind: `%s' (expected callable|jump_target|data|all)", optarg);
                }
                xasm_args.xref_summary_kind = optarg;
            } else if (strcmp(long_options[index].name, "xref-summary-limit") == 0) {
                long lim;
                if (!parse_long_value(optarg, &lim) || lim <= 0) {
                    cli_error("invalid value for --xref-summary-limit: `%s' (must be >= 1)", optarg);
                }
                xasm_args.xref_summary_limit = (int)lim;
            } else if (strcmp(long_options[index].name, "xref-summary-top-referrers") == 0) {
                long n;
                if (!parse_long_value(optarg, &n) || n <= 0) {
                    cli_error("invalid value for --xref-summary-top-referrers: `%s' (must be >= 1)", optarg);
                }
                xasm_args.xref_summary_top_referrers = (int)n;
            } else if (strcmp(long_options[index].name, "xref-summary-nearby-window") == 0) {
                long w;
                if (!parse_long_value(optarg, &w) || w < 0) {
                    cli_error("invalid value for --xref-summary-nearby-window: `%s' (must be >= 0)", optarg);
                }
                xasm_args.xref_summary_nearby_window = (int)w;
            } else if (strcmp(long_options[index].name, "xref-summary-include") == 0) {
                xasm_args.xref_summary_include = optarg;
            } else if (strcmp(long_options[index].name, "xref-summary-exclude") == 0) {
                xasm_args.xref_summary_exclude = optarg;
            } else if (strcmp(long_options[index].name, "analyze-index-patterns") == 0) {
                xasm_args.analyze_index_patterns = 1;
            } else if (strcmp(long_options[index].name, "index-patterns-output") == 0) {
                xasm_args.index_patterns_output = optarg;
            } else if (strcmp(long_options[index].name, "index-patterns-format") == 0) {
                index_patterns_format fmt;
                if (!parse_index_patterns_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --index-patterns-format: `%s' (expected json|ndjson|text)", optarg);
                }
                xasm_args.index_patterns_format = fmt;
            } else if (strcmp(long_options[index].name, "index-patterns-split-pairs") == 0) {
                xasm_args.index_patterns_split_pairs = optarg;
            } else if (strcmp(long_options[index].name, "data-consumers") == 0) {
                xasm_args.data_consumers = 1;
            } else if (strcmp(long_options[index].name, "data-consumers-output") == 0) {
                xasm_args.data_consumers_output = optarg;
            } else if (strcmp(long_options[index].name, "data-consumers-format") == 0) {
                data_consumers_format fmt;
                if (!parse_data_consumers_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --data-consumers-format: `%s' (expected json|ndjson|text)", optarg);
                }
                xasm_args.data_consumers_format = fmt;
            } else if (strcmp(long_options[index].name, "analyze-data-coverage") == 0) {
                xasm_args.analyze_data_coverage = 1;
            } else if (strcmp(long_options[index].name, "data-coverage-output") == 0) {
                xasm_args.data_coverage_output = optarg;
            } else if (strcmp(long_options[index].name, "data-coverage-format") == 0) {
                data_coverage_format fmt;
                if (!parse_data_coverage_format_value(optarg, &fmt)) {
                    cli_error("invalid value for --data-coverage-format: `%s' (expected json|ndjson|text)", optarg);
                }
                xasm_args.data_coverage_format = fmt;
            } else if (strcmp(long_options[index].name, "include-locals") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_include_locals)) {
                    cli_error("invalid value for --include-locals: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "include-anon") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.xref_include_anon)) {
                    cli_error("invalid value for --include-anon: `%s' (expected true|false)", optarg);
                }
            } else if (strcmp(long_options[index].name, "include-overlaps") == 0) {
                if (!parse_bool_value(optarg, &xasm_args.include_overlaps)) {
                    cli_error("invalid value for --include-overlaps: `%s' (expected true|false)", optarg);
                }
            }
            break;

            case 'V':
            version();
            break;

            case '?':
            /* Error message has been printed by getopt_long */
            exit(1);
            break;

            default:
            /* Forgot to handle a short option, most likely */
            fprintf(stderr, "internal error: unhandled option `%c'\n", key);
            exit(1);
            break;
        }
    }

    /* Must be one additional argument, which is the input file. */
    if (argc-1 != optind) {
        printf("Usage: xasm [OPTION...] FILE\nTry `xasm --help' or `xasm --usage' for more information.\n");
        exit(1);
    }
    else {
        xasm_args.input_file = argv[optind];
    }

    if ((xasm_args.source_model_profile || xasm_args.source_model_diagnostics) && !xasm_args.source_model)
        cli_error("source-model profile/diagnostics require --source-model");
    if (xasm_args.source_model && (!xasm_args.pure_binary || xasm_args.command_line_definitions))
        cli_error("--source-model requires --pure-binary and forbids -D/--define");
    if (xasm_args.xref_data) {
        if (xasm_args.xref_file == NULL) {
            cli_error("--xref-data=true requires --xref=FILE");
        }
        if (xasm_args.xref_format != XREF_FORMAT_JSON) {
            cli_error("--xref-data=true requires --xref-format=json in the initial implementation");
        }
    }

    if (xasm_args.xref_instructions) {
        if (xasm_args.xref_file == NULL || xasm_args.xref_format != XREF_FORMAT_JSON) {
            cli_error("--xref-instructions=true requires --xref=FILE and --xref-format=json");
        }
        if (!xasm_args.pure_binary) {
            cli_error("--xref-instructions=true requires --pure-binary");
        }
    }

    if (xasm_args.instruction_records_file && !xasm_args.dependency_manifest)
        cli_error("--instruction-records-output requires --dependency-manifest");

    if ((xasm_args.fceux_nl_rom_prefix != NULL || xasm_args.fceux_nl_ram_file != NULL)
        && !xasm_args.pure_binary)
        cli_error("--fceux-nl-rom-prefix/--fceux-nl-ram-output require --pure-binary "
                  "(resolved addresses aren't final in relocatable/object output)");

    if (xasm_args.fceux_nl_mirror_16k && xasm_args.fceux_nl_rom_prefix == NULL)
        cli_error("--fceux-nl-mirror-16k requires --fceux-nl-rom-prefix=PREFIX");

    if (xasm_args.dependency_manifest && (!xasm_args.pure_binary
        || (xasm_args.xref_file && xasm_args.xref_format != XREF_FORMAT_JSON)))
        cli_error("--dependency-manifest requires --pure-binary and JSON xref");

    if (xasm_args.xref_include_owner) {
        if (xasm_args.xref_file == NULL) {
            cli_error("--xref-include-owner=true requires --xref=FILE");
        }
        if (xasm_args.xref_format != XREF_FORMAT_JSON) {
            cli_error("--xref-include-owner=true requires --xref-format=json in the initial implementation");
        }
    }

    if (xasm_args.listing_file == NULL && xasm_args.listing_format_set) {
        warn_global("W0017", "--listing-format is ignored because --listing is not set");
    }
    return 1;
}

/*---------------------------------------------------------------------------*/

/**
 * Changes the extension of a filename.
 * @param infile Filename whose extension to change
 * @param ext New extension
 * @param outfile Destination filename
 * @param outfile_size Destination buffer size
 */
static void change_extension(const char *infile, const char *ext, char *outfile, size_t outfile_size)
{
    const char *p;
    /* Find the last dot. */
    p = strrchr(infile, '.');
    if (p == NULL) {
        /* There is no dot, simply concatenate extension. */
        snprintf(outfile, outfile_size, "%s.%s", infile, ext);
    }
    else {
        /* Copy the name up to and including the last dot */
        strncpy(outfile, infile, p - infile + 1);
        outfile[p - infile + 1] = '\0';
        /* Then concatenate the extension. */
        strcat(outfile, ext);
    }
}

/*---------------------------------------------------------------------------*/

/**
 * Prints message only if --verbose option was given to assembler.
 */
static void verbose(const char *s)
{
    if (xasm_args.verbose) {
        printf("%s\n", s);
    }
}

/**
 * Gets total number of errors (parsing + semantics).
 */
static int total_errors()
{
    return yynerrs + err_count;
}

#define COMPARE_SOURCE_TEXT_MAX 1024

typedef struct tag_compare_mismatch {
    long index;
    long output_offset;
    unsigned char expected;
    unsigned char actual;
    int has_cpu_address;
    long cpu_address;
    int has_source;
    listing_lookup_result source;
    char source_text[COMPARE_SOURCE_TEXT_MAX];
} compare_mismatch;

static int read_file_bytes(const char *path, unsigned char **data, long *size, int is_input)
{
    FILE *fp;
    long n;
    unsigned char *buf = NULL;
    size_t got;

    if (path == NULL || data == NULL || size == NULL) {
        return 0;
    }

    fp = is_input ? dependencies_open(path, "rb", DEP_COMPARISON) : fopen(path, "rb");
    if (fp == NULL) {
        return 0;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0;
    }
    n = ftell(fp);
    if (n < 0) {
        fclose(fp);
        return 0;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return 0;
    }

    if (n > 0) {
        buf = (unsigned char *)malloc((size_t)n);
        if (buf == NULL) {
            fclose(fp);
            return 0;
        }
        got = fread(buf, 1, (size_t)n, fp);
        if ((long)got != n) {
            free(buf);
            fclose(fp);
            return 0;
        }
    }

    fclose(fp);
    *data = buf;
    *size = n;
    return 1;
}

static void read_source_line(const char *filename, int line, char *buf, int buf_size)
{
    FILE *fp;
    char *p;
    int current;

    if (buf == NULL || buf_size <= 0) {
        return;
    }
    buf[0] = '\0';

    if (filename == NULL || line <= 0) {
        return;
    }

    fp = dependencies_open(filename, "r", DEP_ANALYSIS_SOURCE);
    if (fp == NULL) {
        return;
    }

    current = 0;
    while (current < line) {
        if (fgets(buf, buf_size, fp) == NULL) {
            buf[0] = '\0';
            fclose(fp);
            return;
        }
        current++;
    }
    fclose(fp);

    p = strrchr(buf, '\n');
    if (p != NULL) {
        *p = '\0';
    }
    p = strrchr(buf, '\r');
    if (p != NULL) {
        *p = '\0';
    }
}

static void print_json_escaped(FILE *fp, const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    fputc('"', fp);
    if (p != NULL) {
        while (*p != '\0') {
            unsigned char c = *p++;
            switch (c) {
                case '\"': fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp); break;
                case '\f': fputs("\\f", fp); break;
                case '\n': fputs("\\n", fp); break;
                case '\r': fputs("\\r", fp); break;
                case '\t': fputs("\\t", fp); break;
                default:
                if (c < 0x20) {
                    fprintf(fp, "\\u%04X", c);
                } else {
                    fputc(c, fp);
                }
                break;
            }
        }
    }
    fputc('"', fp);
}

static int run_compare(astnode *root)
{
    unsigned char *assembled_data = NULL;
    unsigned char *reference_data = NULL;
    long assembled_size = 0;
    long reference_size = 0;
    long available_assembled;
    long available_reference;
    long compared_length;
    long i;
    int mismatch_total = 0;
    int mismatch_reported = 0;
    int max_mismatches = xasm_args.compare_max_mismatches;
    compare_mismatch *mismatches = NULL;
    int exit_code = 0;

    if (!read_file_bytes(output_batch_read_path(xasm_args.output_file), &assembled_data, &assembled_size, 0)) {
        fprintf(stderr, "error: could not read `%s'\n", xasm_args.output_file);
        return 3;
    }
    if (!read_file_bytes(xasm_args.compare_file, &reference_data, &reference_size, 1)) {
        fprintf(stderr, "error: could not read `%s'\n", xasm_args.compare_file);
        free(assembled_data);
        return 3;
    }

    available_assembled = (xasm_args.compare_offset < assembled_size)
                        ? (assembled_size - xasm_args.compare_offset)
                        : 0;
    available_reference = (xasm_args.compare_offset < reference_size)
                        ? (reference_size - xasm_args.compare_offset)
                        : 0;

    if (xasm_args.compare_length >= 0) {
        compared_length = xasm_args.compare_length;
    } else {
        compared_length = (available_assembled < available_reference)
                        ? available_assembled
                        : available_reference;
    }
    if (compared_length > available_assembled) {
        compared_length = available_assembled;
    }
    if (compared_length > available_reference) {
        compared_length = available_reference;
    }
    if (compared_length < 0) {
        compared_length = 0;
    }

    mismatches = (compare_mismatch *)calloc((size_t)max_mismatches, sizeof(compare_mismatch));
    if (mismatches == NULL) {
        fprintf(stderr, "error: out of memory while comparing output\n");
        free(assembled_data);
        free(reference_data);
        return 3;
    }

    for (i = 0; i < compared_length; ++i) {
        long output_offset = xasm_args.compare_offset + i;
        unsigned char expected = reference_data[output_offset];
        unsigned char actual = assembled_data[output_offset];
        if (expected != actual) {
            compare_mismatch *m;
            listing_lookup_result lookup;

            mismatch_total++;
            if (mismatch_reported >= max_mismatches) {
                break;
            }

            m = &mismatches[mismatch_reported];
            m->index = mismatch_total;
            m->output_offset = output_offset;
            m->expected = expected;
            m->actual = actual;
            m->has_cpu_address = 0;
            m->cpu_address = 0;
            m->has_source = 0;
            m->source.file = NULL;
            m->source.line = 0;
            m->source.column = 0;
            m->source.cpu_address = 0;
            m->source.cpu_address_known = 0;
            m->source_text[0] = '\0';

            if (xasm_args.pure_binary && listing_lookup_output_offset(root, output_offset, &lookup)) {
                m->has_source = 1;
                m->source = lookup;
                read_source_line(lookup.file, lookup.line, m->source_text, sizeof(m->source_text));
                if (lookup.cpu_address_known) {
                    m->has_cpu_address = 1;
                    m->cpu_address = (long)(lookup.cpu_address & 0xFFFF);
                }
            }

            if (!m->has_cpu_address && xasm_args.compare_cpu_base_set) {
                m->has_cpu_address = 1;
                m->cpu_address = xasm_args.compare_cpu_base + output_offset;
            }

            mismatch_reported++;
        }
    }

    if (xasm_args.compare_format == COMPARE_FORMAT_JSON) {
        int j;
        printf("{\n");
        printf("  \"version\": \"1\",\n");
        printf("  \"reference_file\": ");
        print_json_escaped(stdout, xasm_args.compare_file);
        printf(",\n");
        printf("  \"assembled_file\": ");
        print_json_escaped(stdout, xasm_args.output_file);
        printf(",\n");
        printf("  \"compared_length\": %ld,\n", compared_length);
        printf("  \"match\": %s,\n", (mismatch_total == 0) ? "true" : "false");
        printf("  \"mismatches\": [");
        for (j = 0; j < mismatch_reported; ++j) {
            compare_mismatch *m = &mismatches[j];
            if (j > 0) {
                printf(",");
            }
            printf("\n    {");
            printf("\"index\": %ld,", m->index);
            printf("\"output_offset\": %ld,", m->output_offset);
            if (m->has_cpu_address) {
                printf("\"cpu_address\": \"0x%04lX\",", m->cpu_address & 0xFFFF);
            } else {
                printf("\"cpu_address\": null,");
            }
            printf("\"expected_hex\": \"%02X\",", m->expected);
            printf("\"actual_hex\": \"%02X\",", m->actual);
            printf("\"source\": ");
            if (m->has_source) {
                printf("{\"file\": ");
                print_json_escaped(stdout, m->source.file != NULL ? m->source.file : "");
                printf(", \"line\": %d, \"column\": %d, \"source_text\": ", m->source.line, m->source.column);
                print_json_escaped(stdout, m->source_text);
                printf("}");
            } else {
                printf("null");
            }
            printf("}");
        }
        if (mismatch_reported > 0) {
            printf("\n");
        }
        printf("  ]\n");
        printf("}\n");
    } else if (mismatch_total > 0) {
        int j;
        for (j = 0; j < mismatch_reported; ++j) {
            compare_mismatch *m = &mismatches[j];
            if (m->has_cpu_address) {
                printf("mismatch #%ld at output+0x%04lX (CPU $%04lX): expected %02X got %02X\n",
                       m->index,
                       m->output_offset & 0xFFFF,
                       m->cpu_address & 0xFFFF,
                       m->expected,
                       m->actual);
            } else {
                printf("mismatch #%ld at output+0x%04lX: expected %02X got %02X\n",
                       m->index,
                       m->output_offset & 0xFFFF,
                       m->expected,
                       m->actual);
            }
            if (m->has_source) {
                printf("source: %s:%d:%d  %s\n",
                       m->source.file != NULL ? m->source.file : "",
                       m->source.line,
                       m->source.column,
                       m->source_text);
            }
        }
    }

    if (mismatch_total > 0) {
        exit_code = 5;
    }

    free(mismatches);
    free(assembled_data);
    free(reference_data);
    return exit_code;
}

/**
 * Program entrypoint.
 */
/* Diagnostic readers use AST location paths, which can differ from the source
 * resolver's paths. Reserve them before any output can truncate a later read. */

/* The manifest reserves its own destination at startup. Every other output,
   including expanded analysis paths and the binary staging path, is validated
   here before the first output file is opened. */
static int validate_output_destinations(const xasm_arguments *args,
                                        const analysis_output_plan *analysis_outputs,
                                        const char *binary_output,
                                        const char *binary_temporary)
{
    struct stat staging;
    if (!(dependencies_output(binary_output)
        && dependencies_output(binary_temporary)
        && dependencies_output(args->listing_file)
        && validate_analysis_outputs(analysis_outputs)
        && (!args->xref_summary || dependencies_output(args->xref_summary_output))
        && (!args->analyze_index_patterns || dependencies_output(args->index_patterns_output))
        && (!args->data_consumers || dependencies_output(args->data_consumers_output))
        && (!args->analyze_data_coverage || dependencies_output(args->data_coverage_output)))) return 0;
    if (lstat(binary_temporary, &staging) == 0 && !S_ISREG(staging.st_mode)) {
        fprintf(stderr, "error: binary staging path is not a regular file: %s\n", binary_temporary);
        return 0;
    }
    return 1;
}

static FILE *open_binary_temporary(const char *path)
{
    struct stat staging;
    FILE *fp;
    int created = 1;
    /* A FIFO substituted after validation must not block this open. Check the
       opened descriptor before truncating or writing any bytes. */
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_NONBLOCK, 0666);
    if (fd < 0 && errno == EEXIST) {
        created = 0;
        fd = open(path, O_WRONLY | O_NOFOLLOW | O_NONBLOCK);
    }
    if (fd < 0) return NULL;
    if (fstat(fd, &staging) != 0 || !S_ISREG(staging.st_mode)) {
        close(fd);
        if (created) remove(path);
        return NULL;
    }
    fp = ftruncate(fd, 0) == 0 ? fdopen(fd, "wb") : NULL;
    if (fp == NULL) {
        close(fd);
        remove(path);
    }
    return fp;
}

int main(int argc, char *argv[]) {
    FILE *output_fp;
    int output_generated = 0;
    int exit_code = 0;
    char *default_outfile = 0;
    int needs_instruction_provenance;
    int needs_output_protection;
    int needs_analysis;
    int assembly_ready;
    int destinations_validated = 0;
    const char *binary_outfile = NULL;
    char *tmp_outfile = NULL;
    analysis_result *analysis = NULL;
    analysis_output_plan *analysis_outputs = NULL;
    const char *model_comparison = "not_requested", *model_audit = "not_requested";
    int model_destinations = 0;

    /* Working directory is needed for include statements */
    xasm_path = getcwd(NULL, 0);

    /* Create global symbol table (auto-pushed on stack) */
    symbol_table = symtab_create();
    if (symbol_table == NULL) {
        fprintf(stderr, "error: out of memory creating symbol table\n");
        free(xasm_path);
        return 1;
    }

    /* Parse our arguments. */
    dependencies_arguments(argc, argv);
    if (!parse_arguments(argc, argv)) { exit_code = 1; goto cleanup; }
    if (xasm_args.compare_file) model_comparison = "not_run";
    if (xasm_args.audit_raw_addresses) model_audit = "not_run";
    if (symtab_failed()) { exit_code = 1; goto symbol_failure; }

    if (!xasm_args.pure_binary && (xasm_args.xref_file || xasm_args.instruction_records_file ||
        xasm_args.fceux_nl_rom_prefix || xasm_args.fceux_nl_ram_file || xasm_args.xref_summary ||
        xasm_args.analyze_index_patterns || xasm_args.data_consumers || xasm_args.analyze_data_coverage ||
        xasm_args.audit_raw_addresses)) {
        fprintf(stderr, "error: structured analysis requires --pure-binary\n");
        exit_code = 1; goto cleanup;
    }
    if (xasm_args.xref_instructions || xasm_args.instruction_records_file || xasm_args.fceux_nl_ram_file || source_model_enabled())
        astnode_capture_source_locations(1);
    if (source_model_enabled()) astnode_capture_source_model(1);
    if (xasm_args.listing_file) {
        if (!xasm_args.pure_binary) {
            fprintf(stderr, "error: listings require --pure-binary\n");
            exit_code = 1;
            goto cleanup;
        }
    }

    /* Whether anything requested needs capture_instruction_provenance()
       installed (see prepare_xref_instruction_provenance): computed once
       here so every site that gates on it -- install, finalize, and the
       root_node fallback below -- can't drift out of sync with each other
       as reasons to need it are added. */
    needs_instruction_provenance =
        xasm_args.xref_instructions || xasm_args.instruction_records_file || xasm_args.fceux_nl_ram_file;

    needs_output_protection = xasm_args.dependency_manifest
        || xasm_args.fceux_nl_rom_prefix || xasm_args.fceux_nl_ram_file;
    needs_output_protection = 1;
    needs_analysis = xasm_args.xref_file || xasm_args.instruction_records_file
        || xasm_args.fceux_nl_rom_prefix || xasm_args.fceux_nl_ram_file;

    if ((xasm_args.dependency_manifest || source_model_enabled())
        && !dependencies_start(program_version, xasm_args.dependency_manifest)) {
        exit_code = 3;
        goto cleanup;
    }

    if (!xasm_args.dependency_manifest && !source_model_enabled() && needs_output_protection
        && !dependencies_start_output_protection()) {
        exit_code = 3;
        goto cleanup;
    }

    if (needs_instruction_provenance
        && !prepare_xref_instruction_provenance(
            xasm_args.xref_instructions || xasm_args.instruction_records_file != NULL)) {
        fprintf(stderr, "error: could not initialize instruction provenance\n");
        err_count++;
    }

    if (source_model_enabled()) {
        if (!dependencies_output(xasm_args.source_model) ||
            !dependencies_output(xasm_args.source_model_diagnostics)) { exit_code = 3; goto cleanup; }
        model_destinations = 1;
    }
    /* Open input for scanning */
    if (!yybegin(xasm_args.input_file,
                 xasm_args.swap_parens,
                 xasm_args.case_insensitive)) {
        fprintf(stderr, "error: could not open `%s' for reading\n", xasm_args.input_file);
        if (source_model_enabled()) fprintf(stderr, "error: SOURCE_MODEL_IO_ERROR: root source could not be acquired\n");
        exit_code = dependencies_failed() ? 3 : 1;
        goto cleanup;
    }

 /* Parse it into a syntax tree */
    //yydebug = -1;
    verbose("Parsing input...");
    if (yyparse() != 0) {
        source_model_capture(root_node);
        exit_code = 1; goto cleanup;
    }

    if (root_node == NULL && source_model_enabled()) root_node = astnode_create(LIST_NODE, loc_preserve);
    if (root_node == NULL) {
        if (xasm_args.listing_file)
            root_node = astnode_create(LIST_NODE, loc_preserve);
        if (xasm_args.listing_file && root_node == NULL) { exit_code = 3; goto cleanup; }
        if (needs_instruction_provenance || xasm_args.fceux_nl_rom_prefix || xasm_args.dependency_manifest)
            root_node = astnode_create(LIST_NODE, loc_preserve);
        if (root_node == NULL) {
            exit_code = (needs_instruction_provenance || xasm_args.fceux_nl_rom_prefix || xasm_args.dependency_manifest) ? 3 : 0;
            goto cleanup;
        }
    }

    if (xasm_args.xref_file != NULL
        && xasm_args.xref_format == XREF_FORMAT_JSON
        && !prepare_xref_data_directive_provenance(root_node)) {
        fprintf(stderr, "error: could not initialize data-directive xref provenance\n");
        err_count++;
    }

    if (!source_model_capture(root_node)) { exit_code = source_model_collection_failed() ? 3 : 1; goto cleanup; }
    if (yynerrs == 0) ir_frontend_process(root_node);
    if (symtab_failed()) { exit_code = 1; goto symbol_failure; }

    /* Print the final AST (debugging) */
//    astnode_print(root_node, 0);


    /* Exercise the ownership boundary on every invocation. Layout
     * and encoding must work after both the parser AST and namespace die. */
    if (total_errors() == 0) {
        symtab_pop();
        symtab_finalize(symbol_table);
        symbol_table = NULL;
        astnode_finalize(root_node);
        root_node = NULL;
        ir_frontend_finish();
    }

    /* Diagnostic listings also require a complete destination plan. Their
       analysis collects layout without requiring exportable names or operands. */
    assembly_ready = total_errors() == 0;
    if (assembly_ready || (needs_output_protection && xasm_args.listing_file != NULL)) {
        binary_outfile = xasm_args.output_file;
        if (binary_outfile == NULL) {
            /* Create default name of output */
            const char *default_ext = "o";
            size_t default_outfile_len = strlen(xasm_args.input_file)
                                       + /*dot*/1 + strlen(default_ext) + 1;
            default_outfile = (char *)malloc(default_outfile_len);
            if (default_outfile == NULL) { exit_code = 3; goto cleanup; }
            change_extension(xasm_args.input_file, default_ext, default_outfile, default_outfile_len);
            binary_outfile = default_outfile;
            if (assembly_ready) xasm_args.output_file = default_outfile;
        }
        if (needs_output_protection && !dependencies_protect_source(xasm_args.compare_file))
            goto cleanup;
        if (assembly_ready && needs_output_protection && xasm_args.compare_file) {
            FILE *reference = dependencies_open(xasm_args.compare_file, "rb", DEP_COMPARISON);
            if (!reference) {
                fprintf(stderr, "error: could not read `%s'\n", xasm_args.compare_file);
                exit_code = 3;
                goto cleanup;
            }
            fclose(reference);
        }
        /* Collect once, then expand the exact destinations before publication. */
        if (needs_analysis) {
            analysis_options options = {
                .pure_binary = xasm_args.pure_binary,
                .include_data = assembly_ready && xasm_args.xref_data,
                .include_instructions = assembly_ready
                    && (xasm_args.xref_instructions || xasm_args.instruction_records_file != NULL),
                .include_owner = assembly_ready && xasm_args.xref_include_owner,
                .include_locals = xasm_args.xref_include_locals,
                .include_anon = xasm_args.xref_include_anon,
                .collect_rom_layout = xasm_args.fceux_nl_rom_prefix != NULL,
                .diagnostic_only = !assembly_ready,
                .collect_ram_names = assembly_ready && xasm_args.fceux_nl_ram_file != NULL
            };
            analysis_output_options outputs = {
                .xref_file = xasm_args.xref_file,
                .format = (xref_format)xasm_args.xref_format,
                .xref_instructions = xasm_args.xref_instructions,
                .instruction_records_file = xasm_args.instruction_records_file,
                .rom_prefix = xasm_args.fceux_nl_rom_prefix,
                .ram_file = xasm_args.fceux_nl_ram_file,
                .mirror_16k = xasm_args.fceux_nl_mirror_16k,
                .source_file = xasm_args.input_file,
                .output_file = binary_outfile
            };
            analysis = collect_analysis(root_node, &options);
            if (analysis == NULL) {
                fprintf(stderr, "error: could not collect assembly analysis\n");
                exit_code = 3;
                goto cleanup;
            }
            analysis_outputs = plan_analysis_outputs(analysis, &outputs);
            if (analysis_outputs == NULL) {
                fprintf(stderr, "error: could not plan analysis destinations\n");
                exit_code = 3;
                goto cleanup;
            }
            if (assembly_ready && !prepare_analysis_outputs(analysis, analysis_outputs)) {
                exit_code = 3;
                goto cleanup;
            }
        }
        size_t tmp_len = strlen(binary_outfile) + 5;
        tmp_outfile = (char *)malloc(tmp_len);
        if (tmp_outfile == NULL) {
            fprintf(stderr, "error: out of memory\n");
            exit_code = 3;
            goto cleanup;
        }
        snprintf(tmp_outfile, tmp_len, "%s.tmp", binary_outfile);
        if (!validate_output_destinations(&xasm_args, analysis_outputs, binary_outfile, tmp_outfile)) {
            exit_code = 3;
            goto cleanup;
        }
        destinations_validated = 1;
    }
    if (assembly_ready) output_batch_begin();
    if (assembly_ready) {
        output_fp = open_binary_temporary(tmp_outfile);
        if (output_fp == NULL) {
            fprintf(stderr, "error: could not open `%s' for writing\n", tmp_outfile);
            err_count++;
        } else {
            int output_ok;
            verbose("Generating final output...");
            ir_frontend_write(output_fp);
            output_ok = !ferror(output_fp);
            if (fclose(output_fp) != 0) output_ok = 0;
            if (!output_ok) {
                fprintf(stderr, "error: could not write `%s'\n", tmp_outfile);
                err_count++;
            }
            if (total_errors() != 0) {
                remove(tmp_outfile);
                output_generated = 0;
            } else if (analysis != NULL && !analysis_values_resolved(analysis)) {
                /* Collection defers unevaluable values so the writer can give
                   source diagnostics. If it succeeds, analysis is unsupported;
                   preserve all previous outputs rather than publish placeholders. */
                fprintf(stderr, "error: could not collect assembly analysis\n");
                exit_code = 3;
                remove(tmp_outfile);
                output_generated = 0;
            } else {
                if (!output_batch_stage(xasm_args.output_file, tmp_outfile, rename)) {
                    fprintf(stderr, "error: could not rename `%s' to `%s'\n", tmp_outfile, xasm_args.output_file);
                    err_count++;
                    remove(tmp_outfile);
                    output_generated = 0;
                } else {
                    output_generated = 1;
                }
            }
        }
    }

    if ((output_generated || total_errors() != 0) && xasm_args.listing_file != NULL) {
        if (!destinations_validated && !dependencies_output(xasm_args.listing_file)) goto cleanup;
        verbose("Generating listing...");
        if (!generate_listing(root_node,
                              xasm_args.listing_file,
                              (listing_format)xasm_args.listing_format,
                              output_generated,
                              xasm_args.input_file,
                              xasm_args.output_file)) {
            exit_code = 3;
        }
    }

    if ((exit_code == 0) && output_generated && analysis != NULL) {
        verbose("Generating xref...");
        if (!write_analysis_outputs(analysis, analysis_outputs)) exit_code = 3;
    }
    free_analysis(analysis);
    analysis = NULL;
    clear_xref_data_directive_provenance();

    if ((exit_code == 0) && output_generated && xasm_args.xref_summary) {
        verbose("Generating xref summary...");
        if (!generate_xref_summary(root_node,
                                   xasm_args.xref_summary_output,
                                   (xref_summary_format)xasm_args.xref_summary_format,
                                   xasm_args.xref_include_locals,
                                   xasm_args.xref_include_anon,
                                   xasm_args.xref_summary_kind,
                                   xasm_args.xref_summary_limit,
                                   xasm_args.xref_summary_top_referrers,
                                   xasm_args.xref_summary_nearby_window,
                                   xasm_args.xref_summary_include,
                                   xasm_args.xref_summary_exclude,
                                   xasm_args.input_file,
                                   xasm_args.output_file,
                                   xasm_args.pure_binary)) {
            exit_code = 6;
        }
    }

    if ((exit_code == 0) && output_generated && xasm_args.analyze_index_patterns) {
        verbose("Analyzing index patterns...");
        if (!generate_index_patterns(root_node,
                                     xasm_args.index_patterns_output,
                                     (index_patterns_format)xasm_args.index_patterns_format,
                                     xasm_args.xref_include_locals,
                                     xasm_args.xref_include_anon,
                                     xasm_args.index_patterns_split_pairs,
                                     xasm_args.pure_binary)) {
            exit_code = 7;
        }
    }

    if ((exit_code == 0) && output_generated && xasm_args.data_consumers) {
        verbose("Aggregating data consumers...");
        if (!generate_data_consumers(root_node,
                                     xasm_args.data_consumers_output,
                                     (data_consumers_format)xasm_args.data_consumers_format,
                                     xasm_args.include_overlaps,
                                     xasm_args.index_patterns_split_pairs,
                                     xasm_args.pure_binary)) {
            exit_code = 8;
        }
    }

    if ((exit_code == 0) && output_generated && xasm_args.analyze_data_coverage) {
        verbose("Analyzing data coverage...");
        if (!generate_data_coverage(root_node,
                                    xasm_args.data_coverage_output,
                                    (data_coverage_format)xasm_args.data_coverage_format,
                                    xasm_args.include_overlaps,
                                    xasm_args.index_patterns_split_pairs,
                                    xasm_args.pure_binary)) {
            exit_code = 9;
        }
    }

    if ((exit_code == 0) && output_generated && xasm_args.audit_raw_addresses) {
        int findings;
        verbose("Running raw-address audit...");
        findings = run_raw_address_audit(root_node,
                                         xasm_args.audit_level_error,
                                         xasm_args.audit_output_json,
                                         xasm_args.audit_rom_range_set,
                                         xasm_args.audit_rom_lo,
                                         xasm_args.audit_rom_hi);
        if (findings >= 0) model_audit = findings ? "findings" : "clear";
        if (findings < 0) {
            exit_code = 3;
        } else if (xasm_args.audit_level_error && findings > 0) {
            exit_code = 4;
        }
    }

    if ((exit_code == 0) && output_generated && xasm_args.compare_file != NULL) {
        verbose("Comparing output...");
        exit_code = run_compare(root_node);
        model_comparison = exit_code == 0 ? "equal" : exit_code == 5 ? "mismatch" : "not_run";
    }

    goto cleanup;
symbol_failure:
    fprintf(stderr, "error: out of memory building symbol table\n");
cleanup:
    free_analysis(analysis);
    free_analysis_outputs(analysis_outputs);
    clear_xref_data_directive_provenance();
    if (xasm_args.dependency_manifest && exit_code == 0 && total_errors() == 0
        && output_generated && !dependencies_write(xasm_args.dependency_manifest)) exit_code = 3;
    if (source_model_enabled() && source_model_collection_failed()) exit_code = 3;
    if (source_model_enabled() && source_model_has_source() && model_destinations && !dependencies_failed()) {
        int certified = output_generated && !total_errors() && !source_model_failed() &&
                        (exit_code == 0 || exit_code == 4 || exit_code == 5);
        if (!dependencies_validate()) exit_code = 3;
        else if (certified) {
            if (!source_model_write(xasm_args.source_model, 1, model_comparison, model_audit, exit_code)) exit_code = 3;
        } else if (xasm_args.source_model_diagnostics) {
            if (!destinations_validated) {
                /* A parser error can precede normal output planning. Reserve
                 * every fixed destination before a diagnostic file is written. */
                const char *out = xasm_args.output_file;
                if (!out) {
                    size_t size = strlen(xasm_args.input_file) + 3;
                    default_outfile = malloc(size);
                    if (!default_outfile) { exit_code = 3; goto model_done; }
                    change_extension(xasm_args.input_file, "o", default_outfile, size);
                    out = default_outfile;
                }
                size_t size = strlen(out) + 5;
                tmp_outfile = malloc(size);
                if (!tmp_outfile) { exit_code = 3; goto model_done; }
                snprintf(tmp_outfile, size, "%s.tmp", out);
                if (!validate_output_destinations(&xasm_args, NULL, out, tmp_outfile) ||
                    !dependencies_output(xasm_args.xref_file) ||
                    !dependencies_output(xasm_args.instruction_records_file) ||
                    !dependencies_output(xasm_args.fceux_nl_ram_file)) {
                    exit_code = 3; goto model_done;
                }
            }
            /* Discard the successful-output set before independently publishing
             * a non-executable diagnostic model. */
            output_batch_finish(0);
            if (!source_model_write(xasm_args.source_model_diagnostics, 0, model_comparison, model_audit,
                                    exit_code ? exit_code : 1)) exit_code = 3;
        }
    }
model_done:
    if (source_model_enabled()) source_model_report();
    if (dependencies_failed()) exit_code = 3;
    if (!ir_frontend_analysis_ok()) exit_code = 3;
    {
        /* A comparison mismatch or audit finding is a completed analysis,
         * not an allocation/I/O/serialization failure. Retain its existing
         * exit status and valid artifacts. */
        int publish = (exit_code == 0 || exit_code == 4 || exit_code == 5) && total_errors() == 0;
        if (!output_batch_finish(publish) && publish) {
            if (source_model_enabled()) fprintf(stderr, "error: SOURCE_MODEL_IO_ERROR: could not publish output batch\n");
            exit_code = 3;
        }
    }
    if (source_model_enabled() && dependencies_input_changed())
        fprintf(stderr, "error: SOURCE_MODEL_INPUT_CHANGED: input changed or became unavailable\n");
    free(tmp_outfile);
    source_model_clear();
    dependencies_clear();

    /* Cleanup */
    verbose("cleaning up...");
    symtab_pop();
    symtab_finalize(symbol_table);
    astnode_finalize(root_node);
    clear_xref_instruction_provenance();
    ir_frontend_clear();

    if (default_outfile)
        free(default_outfile);

    if (xasm_args.include_path_count > 0) {
        int i;
        for (i = 0; i < xasm_args.include_path_count; ++i)
            free(xasm_args.include_paths[i]);
        free(xasm_args.include_paths);
    }

    free(xasm_path);

    if ((xasm_args.dependency_manifest || source_model_enabled()) && exit_code == 3) return 3;
    if (total_errors() != 0) {
        return 1;
    }
    return exit_code;
}
