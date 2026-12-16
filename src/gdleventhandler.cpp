/***************************************************************************
            gdleventhandler.hpp  -  global event handler routine 
                             -------------------
    begin                : February 23 2004
    copyright            : (C) 2004 by Marc Schellens
    email                : m_schellens@users.sf.net
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

// later this should become a thread
// right now its called in DInterpreter::NoReadline(...) or via readline

#include "includefirst.hpp"

#ifdef __APPLE__
#include <time.h>
#endif

#include "gdleventhandler.hpp"
#include "graphicsdevice.hpp"
#include "gdl2gdl.hpp"

#ifdef HAVE_LIBWXWIDGETS
#include "gdlwidget.hpp"
#endif

using namespace std;
const long SLEEP = 10000000; // 10ms
static struct timespec delay={0,SLEEP};

int GDLEventHandler()
{
#if !defined(_WIN32)
  if (iAmMaster) {
	g2gEventDispatcher();
  }
#endif
#ifdef HAVE_LIBWXWIDGETS
  if (useWxWidgets) GDLWidget::HandleUnblockedWidgetEvents();
#endif
  GraphicsDevice::HandleEvents();
#ifdef _WIN32 
    Sleep(10); // this just to quiet down the character input from readline. 2 was not enough. 20 was ok.
#else
    nanosleep(&delay, NULL);
#endif  
  return 0;
}

// lets wxWidgets and the graphic devices (e.g. X11) process their pending events, used by WAIT
int GDLWxEventHandler()
{
#ifdef HAVE_LIBWXWIDGETS
  if (useWxWidgets) GDLWidget::CallWXEventLoop();
#endif
  GraphicsDevice::HandleEvents();
  return 0;
}
