/*

Copyright (c) 1989  X Consortium

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE X CONSORTIUM BE LIABLE FOR ANY CLAIM, DAMAGES OR
OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.

Except as contained in this notice, the name of the X Consortium shall
not be used in advertising or otherwise to promote the sale, use or
other dealings in this Software without prior written authorization
from the X Consortium.

*/

/*
 * get_load - get GPU load
 *
 * Authors:  Many and varied...
 *
 * Call InitLoadPoint() to initialize.
 * GetLoadPoint() is a callback for the StripChart widget.
 */

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include <X11/Intrinsic.h>
#include <stdio.h>
#include <stdlib.h>
#include "xload.h"

/*
 * Temporary: host to run nvidia-smi on, using ssh.  Remove this definition to
 * run nvidia-smi on the local machine.
 */
#define GPU_SSH_HOST "clasper"

/* Fail rather than prompt for a password or hang on an unreachable host */
#ifdef GPU_SSH_HOST
# define GPU_COMMAND_PREFIX \
    "ssh -nTx -o BatchMode=yes -o ConnectTimeout=5 " GPU_SSH_HOST " "
#else
# define GPU_COMMAND_PREFIX ""
#endif

/* Prints one line per GPU, holding its utilization as an integer percentage */
#define GPU_LOAD_COMMAND GPU_COMMAND_PREFIX \
    "nvidia-smi --query-gpu=utilization.gpu --format=csv,noheader,nounits"

void InitLoadPoint(void)
{
}

/*
 * Store the utilization averaged over all GPUs in *load, from 0.0 (idle) to
 * 1.0 (all GPUs fully busy).  Returns False if it could not be determined.
 */
static Boolean
ReadGPULoad(double *load)
{
    char line[256];
    long total = 0;
    int gpus = 0;
    FILE *fp = popen(GPU_LOAD_COMMAND, "r");

    if (fp == NULL)
	return False;

    while (fgets(line, sizeof(line), fp) != NULL) {
	char *end;
	long percent = strtol(line, &end, 10);

	/* GPUs that don't report utilization print "[N/A]" or similar */
	if (end == line || percent < 0 || percent > 100)
	    continue;
	total += percent;
	gpus++;
    }

    if (pclose(fp) != 0 || gpus == 0)
	return False;

    *load = total / (100.0 * gpus);
    return True;
}

void GetLoadPoint(
    Widget	w,		/* unused */
    XtPointer	closure,	/* unused */
    XtPointer	call_data)	/* pointer to (double) return value */
{
    static Boolean worked_before = False;
    static Boolean warned = False;
    double *load = (double *)call_data;

    if (ReadGPULoad(load)) {
	worked_before = True;
	warned = False;
	return;
    }

    if (!worked_before) {
	fprintf(stderr, "xload: couldn't obtain GPU load from nvidia-smi\n");
	exit(EXIT_FAILURE);
    }

    /* Possibly a temporary problem, so keep running */
    if (!warned) {
	fprintf(stderr, "xload: couldn't obtain GPU load from nvidia-smi, "
		"showing 0 until it recovers\n");
	warned = True;
    }
    *load = 0.0;
}
