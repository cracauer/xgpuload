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
#ifdef __FreeBSD__
# include <sys/types.h>
# include <sys/sysctl.h>
#else
# include <glob.h>
#endif
#include "xgpuload.h"

/*
 * Shell commands that print one line per GPU, holding its utilization as an
 * integer percentage.  The eval makes quoting inside the environment variables
 * work.  Commands such as ssh must not read from our terminal, hence /dev/null.
 */
#define NVIDIA_OPTIONS \
    " --query-gpu=utilization.gpu --format=csv,noheader,nounits"

/* The user's own command, run exactly as given */
#define CUSTOM_COMMAND "eval \"$XGPULOAD_COMMAND\" </dev/null"

/* The user's replacement for "nvidia-smi", e.g. "ssh somehost nvidia-smi" */
#define CUSTOM_NVIDIA_COMMAND \
    "eval \"$XGPULOAD_NVIDIA_SMI" NVIDIA_OPTIONS "\" </dev/null"

/* Fails quietly if there is no nvidia-smi, as we then look for AMD GPUs */
#define NVIDIA_COMMAND \
    "command -v nvidia-smi >/dev/null && nvidia-smi" NVIDIA_OPTIONS " </dev/null"

/*
 * The amdgpu driver provides the same contents for each GPU, in files on Linux
 * and in sysctls on FreeBSD.
 */
#ifdef __FreeBSD__
# define AMD_LOAD_SYSCTL "sys.device.drmn%d.gpu_busy_percent"
# define MAX_DRM_DEVICES 16
#elif !defined(AMD_LOAD_FILES)
# define AMD_LOAD_FILES "/sys/class/drm/card*/device/gpu_busy_percent"
#endif

void InitLoadPoint(void)
{
}

/* Utilization percentages added up over the GPUs that report one */
typedef struct {
    long total;
    int gpus;
} GPUSum;

static void
AddPercentage(const char *text, GPUSum *sum)
{
    char *end;
    long percent = strtol(text, &end, 10);

    /* GPUs that don't report utilization print "[N/A]" or similar */
    if (end == text || percent < 0 || percent > 100)
	return;
    sum->total += percent;
    sum->gpus++;
}

static void
AddPercentages(FILE *fp, GPUSum *sum)
{
    char line[256];

    while (fgets(line, sizeof(line), fp) != NULL)
	AddPercentage(line, sum);
}

/*
 * The functions below store the utilization averaged over all GPUs in *load,
 * from 0.0 (idle) to 1.0 (all GPUs fully busy).  They return False if it could
 * not be determined.
 */

static Boolean
AverageLoad(const GPUSum *sum, double *load)
{
    if (sum->gpus == 0)
	return False;
    *load = sum->total / (100.0 * sum->gpus);
    return True;
}

static Boolean
ReadCommandLoad(const char *command, double *load)
{
    GPUSum sum = { 0, 0 };
    FILE *fp = popen(command, "r");

    if (fp == NULL)
	return False;
    AddPercentages(fp, &sum);
    if (pclose(fp) != 0)
	return False;
    return AverageLoad(&sum, load);
}

#ifdef __FreeBSD__
static Boolean
ReadAMDLoad(double *load)
{
    GPUSum sum = { 0, 0 };

    for (int i = 0; i < MAX_DRM_DEVICES; i++) {
	char name[64], value[64];
	size_t size = sizeof(value) - 1;

	snprintf(name, sizeof(name), AMD_LOAD_SYSCTL, i);
	/* Fails for missing devices and for GPUs of other makers */
	if (sysctlbyname(name, value, &size, NULL, 0) != 0)
	    continue;
	value[size] = '\0';
	AddPercentage(value, &sum);
    }
    return AverageLoad(&sum, load);
}
#else
static Boolean
ReadAMDLoad(double *load)
{
    GPUSum sum = { 0, 0 };
    glob_t files;

    if (glob(AMD_LOAD_FILES, 0, NULL, &files) != 0)
	return False;
    for (size_t i = 0; i < files.gl_pathc; i++) {
	FILE *fp = fopen(files.gl_pathv[i], "r");

	if (fp != NULL) {
	    AddPercentages(fp, &sum);
	    fclose(fp);
	}
    }
    globfree(&files);
    return AverageLoad(&sum, load);
}
#endif

static Boolean
IsSet(const char *variable)
{
    const char *value = getenv(variable);

    return value != NULL && *value != '\0';
}

static Boolean
ReadGPULoad(double *load)
{
    /* Once one kind of GPU has worked, don't switch to the other */
    static enum { UNKNOWN, NVIDIA, AMD } kind = UNKNOWN;

    if (IsSet("XGPULOAD_COMMAND"))
	return ReadCommandLoad(CUSTOM_COMMAND, load);
    if (IsSet("XGPULOAD_NVIDIA_SMI"))
	return ReadCommandLoad(CUSTOM_NVIDIA_COMMAND, load);

    if (kind != AMD && ReadCommandLoad(NVIDIA_COMMAND, load)) {
	kind = NVIDIA;
	return True;
    }
    if (kind != NVIDIA && ReadAMDLoad(load)) {
	kind = AMD;
	return True;
    }
    return False;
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
	fprintf(stderr, "xgpuload: couldn't obtain GPU load%s\n",
		IsSet("XGPULOAD_COMMAND") ? " from XGPULOAD_COMMAND" :
		IsSet("XGPULOAD_NVIDIA_SMI") ? " from XGPULOAD_NVIDIA_SMI" :
		": found no working nvidia-smi and no AMD GPU");
	exit(EXIT_FAILURE);
    }

    /* Possibly a temporary problem, so keep running */
    if (!warned) {
	fprintf(stderr, "xgpuload: couldn't obtain GPU load, "
		"showing 0 until it recovers\n");
	warned = True;
    }
    *load = 0.0;
}
