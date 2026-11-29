/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "WinSystemXboxGL.h"

#include "ServiceBroker.h"
#include "peripherals/Peripherals.h"
#include "settings/DisplaySettings.h"
#include "windowing/GraphicContext.h"
#include "windowing/WindowSystemFactory.h"
#include "utils/log.h"

#include <hal/video.h>

#include <SDL.h>

void CWinSystemXboxGL::Register()
{
  KODI::WINDOWING::CWindowSystemFactory::RegisterWindowSystem(CreateWinSystem);
}

std::unique_ptr<CWinSystemBase> CWinSystemXboxGL::CreateWinSystem()
{
  return std::make_unique<CWinSystemXboxGL>();
}

void CWinSystemXboxGL::PresentRenderImpl(bool rendered)
{
  if (rendered)
    glFlipNV2A();
}

bool CWinSystemXboxGL::CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res)
{
  if (!SetFullScreen(fullScreen, res, false))
    return false;

  return true;
}

bool CWinSystemXboxGL::SetFullScreen(bool fullScreen, RESOLUTION_INFO& res, bool blankOtherDisplays)
{
  // nxdk-gles11 currently has no context resize API. Changing the video mode
  // underneath its pbkit buffers would leave stale render targets.
  if (m_bRenderCreated && (res.iWidth != m_nWidth || res.iHeight != m_nHeight))
  {
    CLog::Log(LOGERROR, "GLES 1.1: changing display resolution requires a restart");
    return false;
  }

  if (!m_bRenderCreated)
  {
    if (!XVideoSetMode(res.iWidth, res.iHeight, 32, REFRESH_DEFAULT))
      return false;
    m_nWidth = m_width = res.iWidth;
    m_nHeight = m_height = res.iHeight;
  }
  else
    return CRenderSystemGL::ResetRenderSystem(m_nWidth, m_nHeight);

  return true;
}

RESOLUTION_INFO CWinSystemXboxGL::GetResolutionInfo(RESOLUTION res)
{
  RESOLUTION_INFO info;
  switch (res)
  {
  case RES_HDTV_1080i:
    UpdateDesktopResolution(info, "", 1920, 1080, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    break;
  case RES_HDTV_720p:
    UpdateDesktopResolution(info, "", 1280, 720, REFRESH_60HZ, D3DPRESENTFLAG_PROGRESSIVE | D3DPRESENTFLAG_WIDESCREEN);
    break;
  case RES_HDTV_480p_4x3:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_PROGRESSIVE);
    info.iSubtitles = (int)(0.9 * 480);
    info.fPixelRatio = 4320.0f / 4739.0f;
    break;
  case RES_HDTV_480p_16x9:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_PROGRESSIVE | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 4320.0f / 4739.0f*4.0f / 3.0f;
    break;
  case RES_NTSC_4x3:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED);
    info.iSubtitles = (int)(0.9 * 480);
    info.fPixelRatio = 4320.0f / 4739.0f;
    break;
  case RES_NTSC_16x9:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 4320.0f / 4739.0f*4.0f / 3.0f;
    break;
  case RES_PAL_4x3:
    UpdateDesktopResolution(info, "", 720, 576, REFRESH_50HZ, D3DPRESENTFLAG_INTERLACED);
    info.iSubtitles = (int)(0.9 * 576);
    info.fPixelRatio = 128.0f / 117.0f;
    break;
  case RES_PAL_16x9:
    UpdateDesktopResolution(info, "", 720, 576, REFRESH_50HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 128.0f / 117.0f*4.0f / 3.0f;
    break;
  case RES_PAL60_4x3:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED);
    info.iSubtitles = (int)(0.9 * 480);
    info.fPixelRatio = 4320.0f / 4739.0f;
    break;
  case RES_PAL60_16x9:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 4320.0f / 4739.0f*4.0f / 3.0f;
    break;
  default:
    break;
  }
  info.iScreenWidth  = info.iWidth;
  info.iScreenHeight = info.iHeight;
  info.Overscan.right = info.iWidth;
  info.Overscan.bottom = info.iHeight;

  return info;
}

void CWinSystemXboxGL::UpdateResolutions()
{
  // erase previous stored modes
  CDisplaySettings::GetInstance().ClearCustomResolutions();

  VIDEO_MODE xmode;
  void *p = NULL;
  while(XVideoListModes(&xmode, 0, 0, &p))
  {
    // ignore 640 wide modes
    if (xmode.width < 720)
      continue;

    RESOLUTION_INFO info;
    if (xmode.width == 1080)
      info = GetResolutionInfo(RES_HDTV_1080i);
    if (xmode.width == 1280)
      info = GetResolutionInfo(RES_HDTV_720p);
    if (xmode.width == 720)
      info = GetResolutionInfo(RES_HDTV_480p_16x9);
    else
      continue;

    CDisplaySettings::GetInstance().AddResolutionInfo(info);
  }

  // Update desktop resolution to best available resolution
  RESOLUTION_INFO& info = CDisplaySettings::GetInstance().GetResolutionInfo(RES_DESKTOP);
  UpdateDesktopResolution(info, "RES_DESKTOP", xmode.width, xmode.height, xmode.refresh, 0);

  CDisplaySettings::GetInstance().ApplyCalibrations();
}

bool CWinSystemXboxGL::MessagePump()
{
  SDL_Event event;
  while (SDL_PollEvent(&event))
  {
    CServiceBroker::GetPeripherals().UpdateJoystick(event);
  }
  return true;
}
