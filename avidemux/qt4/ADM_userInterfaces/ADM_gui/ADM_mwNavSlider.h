
/***************************************************************************
Custom slider
***************************************************************************/

/***************************************************************************
*                                                                         *
*   This program is free software; you can redistribute it and/or modify  *
*   it under the terms of the GNU General Public License as published by  *
*   the Free Software Foundation; either version 2 of the License, or     *
*   (at your option) any later version.                                   *
*                                                                         *
***************************************************************************/

#pragma once
#include "ADM_toolkitQt.h"

/**
    \class ADM_mwNavSlider
    \brief Main navigation slider. Supports zooming: the slider then covers
           a window [viewStart, viewStart+viewLength] of the video instead of
           the whole duration.
*/
class ADM_mwNavSlider : public ADM_QSlider
{
    Q_OBJECT
protected:
    uint64_t totalDuration, markerATime, markerBTime;
    uint64_t * segments;
    uint32_t numOfSegments;
    // Timeline zoom
    int      zoomLevel;      // 0 = whole video, n = 2^n magnification
    uint64_t viewStart;      // us, only meaningful when zoomLevel > 0
    uint64_t viewLength;     // us, only meaningful when zoomLevel > 0
    uint64_t currentTime;    // us, last known playhead position
    int      wheelZoomAccum; // accumulates small trackpad deltas
    void paintEvent(QPaintEvent *event);
    int  timeToPixel(uint64_t t) const;
    int  maxZoomLevel(void) const;
    void applyZoomLevel(int level);
    void centerOn(uint64_t t);

public:
    ADM_mwNavSlider(QWidget *parent);
    virtual ~ADM_mwNavSlider();

    void setMarkerA(uint64_t frameIndex);
    void setMarkerB(uint64_t frameIndex);
    void setMarkers(uint64_t frameIndexA, uint64_t frameIndexB);
    void setTotalDuration(uint64_t duration);
    void setSegments(uint32_t numOfSegs, uint64_t * segPts);
    void wheelEvent(QWheelEvent *e);

    // Timeline zoom API
    uint64_t getTotalDuration(void) const { return totalDuration; }
    bool     isZoomed(void) const { return zoomLevel > 0; }
    int      getZoomLevel(void) const { return zoomLevel; }
    uint64_t visibleStart(void) const;
    uint64_t visibleLength(void) const;
    uint64_t valueToTime(int value) const;
    int      timeToValue(uint64_t t) const;
    void     setCurrentTime(uint64_t t, bool allowPan);
    void     syncPlayhead(uint64_t t, bool userDragging);
    uint64_t getCurrentTime(void) const { return currentTime; }
    void     zoomIn(void);
    void     zoomOut(void);
    void     zoomReset(void);
signals:
    void sliderAction(int value);
    void zoomChanged(void);
};

