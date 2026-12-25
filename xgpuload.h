
#ifndef _XGPULOAD_H_
#define _XGPULOAD_H_

#include <X11/Intrinsic.h>

/*
 * Definition of the Application resources structure.
 */

typedef struct _XGpuLoadResources {
  Boolean show_label;
  Boolean use_lights;
  String remote;
} XGpuLoadResources;


extern void InitLoadPoint(void);
extern void GetLoadPoint(Widget w, XtPointer closure, XtPointer call_data);
extern void GetRLoadPoint(Widget w, XtPointer closure, XtPointer call_data);

extern XGpuLoadResources resources;

#endif
