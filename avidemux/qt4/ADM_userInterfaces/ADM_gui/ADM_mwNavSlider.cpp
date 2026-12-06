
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
#include <stdio.h>
#include <stdlib.h>
#include "ADM_inttype.h"
#include <QPainter>
#include <QPolygon>
#include <QSlider>
#include <QWheelEvent>
#include "ADM_mwNavSlider.h"
#include "ADM_assert.h"
#include "ADM_default.h"

// Smallest visible window when zoomed: at least 10 s, and never more than
// 100x magnification (the core quantizes slider positions to 1/10000 of the
// duration, so going further would only show the quantization steps).
#define NAV_ZOOM_MIN_WINDOW_US (10LL*1000LL*1000LL)
#define NAV_ZOOM_MAX_FACTOR    100
#define NAV_ZOOM_MAX_LEVEL     12

/**
    \fn ADM_QSlider
*/
ADM_mwNavSlider::ADM_mwNavSlider(QWidget *parent) : ADM_QSlider(parent)
{
    totalDuration= markerATime= markerBTime =0;
    segments = NULL;
    numOfSegments = 0;
    zoomLevel = 0;
    viewStart = viewLength = 0;
    currentTime = 0;
    wheelZoomAccum = 0;
}
/**
    \fn dtor
*/
ADM_mwNavSlider::~ADM_mwNavSlider()
{
    if (segments)
        delete [] segments;
    segments = NULL;
}
/**
    \fn visibleStart
*/
uint64_t ADM_mwNavSlider::visibleStart(void) const
{
    return zoomLevel ? viewStart : 0;
}
/**
    \fn visibleLength
*/
uint64_t ADM_mwNavSlider::visibleLength(void) const
{
    return zoomLevel ? viewLength : totalDuration;
}
/**
    \fn valueToTime
    \brief Slider value -> absolute time (us)
*/
uint64_t ADM_mwNavSlider::valueToTime(int value) const
{
    if (maximum() <= 0)
        return 0;
    double t = (double)visibleStart() + ((double)value * (double)visibleLength()) / (double)maximum();
    if (t < 0) t = 0;
    if (t > (double)totalDuration) t = (double)totalDuration;
    return (uint64_t)t;
}
/**
    \fn timeToValue
    \brief Absolute time (us) -> slider value, clamped to the slider range
*/
int ADM_mwNavSlider::timeToValue(uint64_t t) const
{
    uint64_t len = visibleLength();
    if (!len)
        return 0;
    double v = (((double)t - (double)visibleStart()) * (double)maximum()) / (double)len;
    if (v < 0) v = 0;
    if (v > maximum()) v = maximum();
    return (int)(v + 0.5);
}
/**
    \fn timeToPixel
    \brief Absolute time -> x coordinate in the widget (may be outside 0..width)
*/
int ADM_mwNavSlider::timeToPixel(uint64_t t) const
{
    uint64_t len = visibleLength();
    if (!len)
        return 0;
    double x = (((double)t - (double)visibleStart()) * (double)width()) / (double)len;
    if (x < -100000.) x = -100000.;
    if (x > 100000.) x = 100000.;
    return (int)x;
}
/**
    \fn maxZoomLevel
*/
int ADM_mwNavSlider::maxZoomLevel(void) const
{
    if (!totalDuration)
        return 0;
    uint64_t minWindow = totalDuration / NAV_ZOOM_MAX_FACTOR;
    if (minWindow < NAV_ZOOM_MIN_WINDOW_US)
        minWindow = NAV_ZOOM_MIN_WINDOW_US;
    int level = 0;
    while (level < NAV_ZOOM_MAX_LEVEL && (totalDuration >> (level + 1)) >= minWindow)
        level++;
    return level;
}
/**
    \fn centerOn
    \brief Move the zoomed window so that t is in its middle (clamped to the video)
*/
void ADM_mwNavSlider::centerOn(uint64_t t)
{
    if (!zoomLevel)
        return;
    uint64_t half = viewLength / 2;
    uint64_t start = (t > half) ? t - half : 0;
    if (start + viewLength > totalDuration)
        start = (totalDuration > viewLength) ? totalDuration - viewLength : 0;
    viewStart = start;
}
/**
    \fn applyZoomLevel
*/
void ADM_mwNavSlider::applyZoomLevel(int level)
{
    int maxLevel = maxZoomLevel();
    if (level < 0) level = 0;
    if (level > maxLevel) level = maxLevel;
    if (level == zoomLevel && level != 0)
        return;
    zoomLevel = level;
    if (zoomLevel)
    {
        viewLength = totalDuration >> zoomLevel;
        if (!viewLength)
        {
            zoomLevel = 0;
            viewLength = 0;
        }
    }
    centerOn(currentTime);
    // Reposition the thumb without generating a seek
    bool old = blockSignals(true);
    setValue(timeToValue(currentTime));
    blockSignals(old);
    update();
    emit zoomChanged();
}
void ADM_mwNavSlider::zoomIn(void)    { applyZoomLevel(zoomLevel + 1); }
void ADM_mwNavSlider::zoomOut(void)   { applyZoomLevel(zoomLevel - 1); }
void ADM_mwNavSlider::zoomReset(void) { applyZoomLevel(0); }
/**
    \fn setCurrentTime
    \brief Record the playhead position; when zoomed and allowed, page the
           window so the playhead stays visible.
*/
void ADM_mwNavSlider::setCurrentTime(uint64_t t, bool allowPan)
{
    currentTime = t;
    if (zoomLevel && allowPan && (t < viewStart || t > viewStart + viewLength))
    {
        centerOn(t);
        update();
        emit zoomChanged(); // visible range moved: refresh the range label
    }
}
/**
    \fn syncPlayhead
    \brief Called with the exact playhead time whenever the time display changes.
           Records it (zoom centres on it), and when zoomed and the user isn't
           holding the thumb, pages the view if needed and moves the thumb there.
*/
void ADM_mwNavSlider::syncPlayhead(uint64_t t, bool userDragging)
{
    currentTime = t;
    if (!zoomLevel || !totalDuration || userDragging)
        return;
    if (t < viewStart || t > viewStart + viewLength)
    {
        centerOn(t);
        update();
        emit zoomChanged();
    }
    bool old = blockSignals(true);
    setValue(timeToValue(t));
    blockSignals(old);
}
/**
    \fn paintEvent
*/
void ADM_mwNavSlider::paintEvent(QPaintEvent *event)
{
    bool ltr = (layoutDirection() == Qt::LeftToRight);
    if (segments && (numOfSegments > 0) && (totalDuration > 0LL))
    {
        int pos, prevpos;
        prevpos = -1;
        QPainter painter(this);
        for (uint32_t i=0; i<numOfSegments; i++)
        {
            if (i==0)    // do not draw at the start position
                continue;
            if (segments[i] == ADM_NO_PTS)
                continue;
            pos = timeToPixel(segments[i]);
            if (zoomLevel && (pos < 0 || pos > width()))
                continue; // boundary is outside the zoomed view
            if(pos < 1) pos = 1;
            if(pos > width() - 1) pos = width() - 1;
            if (pos == prevpos)
                painter.setPen(Qt::darkMagenta);
            else
                painter.setPen(Qt::red);
            prevpos = pos;

            if(ltr)
                painter.drawLine(pos, 1, pos, height() - 3);
            else
                painter.drawLine(width() - pos, 1, width() - pos, height() - 3);
        }
        painter.end();
    }

    QSlider::paintEvent(event);

    uint64_t a = markerATime, b = markerBTime;

    if (markerATime > markerBTime)
    {
        b = markerATime;
        a = markerBTime;
    }

    if (totalDuration > 0LL && (a != 0 || b != totalDuration))
    {
        int left  = timeToPixel(a);
        int right = timeToPixel(b);
        bool offLeft  = (left < 0);            // selection starts before the view
        bool offRight = (right > width());     // selection ends after the view
        bool visible  = !(right < 0 || left > width());

        if(left < 1) left = 1;
        if(right < 1) right = 1;
        if(left > width() - 1) left = width() - 1;
        if(right > width() - 1) right = width() - 1;

        QPainter painter(this);
        painter.setPen(Qt::blue);
        if (visible)
        {
            if(ltr)
                painter.drawRect(left, 1, right - left, height() - 3);
            else
                painter.drawRect(width() - right, 1, right - left, height() - 3);
        }
        if (zoomLevel && (offLeft || offRight || !visible))
        {
            // Small arrows at the edges pointing towards markers outside the view
            painter.setBrush(Qt::blue);
            int h = height();
            int mid = h / 2;
            int sz = (h / 3 > 3) ? h / 3 : 3;
            bool anyLeft  = offLeft  || (!visible && right < 0);
            bool anyRight = offRight || (!visible && left > width());
            if (!ltr) { bool tmp = anyLeft; anyLeft = anyRight; anyRight = tmp; }
            if (anyLeft)
            {
                QPolygon p;
                p << QPoint(1, mid) << QPoint(1 + sz, mid - sz) << QPoint(1 + sz, mid + sz);
                painter.drawPolygon(p);
            }
            if (anyRight)
            {
                int w = width() - 2;
                QPolygon p;
                p << QPoint(w, mid) << QPoint(w - sz, mid - sz) << QPoint(w - sz, mid + sz);
                painter.drawPolygon(p);
            }
        }
        painter.end();
    }
}
/**
    \fn setMarkerA
*/
void ADM_mwNavSlider::setMarkerA(uint64_t frameIndex)
{
    setMarkers(frameIndex, markerBTime);
}
/**
    \fn setMarkerB
*/
void ADM_mwNavSlider::setMarkerB(uint64_t frameIndex)
{
    setMarkers(markerATime, frameIndex);
}
/**
    \fn setMarkers
*/
void ADM_mwNavSlider::setMarkers(uint64_t frameIndexA, uint64_t frameIndexB)
{
    if (frameIndexA > totalDuration)
        printf("[ADM_QSlider] Marker A is out of bounds (%" PRIu64", %" PRIu64")\n", markerATime, totalDuration);
    else if (frameIndexB > totalDuration)
        printf("[ADM_QSlider] Marker B is out of bounds (%" PRIu64", %" PRIu64")\n", markerBTime, totalDuration);
    else
    {
        markerATime = frameIndexA;
        markerBTime = frameIndexB;

        repaint();
    }
}
/**
    \fn setTotalDuration
    \brief Keeps the zoom level across edits (cut/paste change the duration),
           clamped to what the new duration allows. A new/closed video resets it.
*/
void ADM_mwNavSlider::setTotalDuration(uint64_t duration)
{
    bool changed = (duration != totalDuration);
    totalDuration = duration;
    if (changed)
    {
        if (!duration)
        {
            zoomLevel = 0;
            viewStart = viewLength = 0;
            currentTime = 0;
            emit zoomChanged();
        }else if (zoomLevel)
        {
            int level = zoomLevel;
            zoomLevel = 0;
            if (currentTime > duration)
                currentTime = duration;
            applyZoomLevel(level);
        }
    }
    repaint();
}
/**
    \fn setSegments
*/
void ADM_mwNavSlider::setSegments(uint32_t numOfSegs, uint64_t * segPts)
{
    if (segments)
        delete [] segments;
    segments = new uint64_t[numOfSegs];
    for (uint32_t i=0; i<numOfSegs; i++)
        segments[i] = segPts[i];
    numOfSegments = numOfSegs;
}
/*
    \fn wheelEvent
    \brief Option/Alt + wheel zooms the timeline, plain wheel keeps the
           original behaviour (keyframe / frame stepping).
 */
void ADM_mwNavSlider::wheelEvent(QWheelEvent *e)
{
#if QT_VERSION < QT_VERSION_CHECK(5,0,0)
    //printf("Wheel : %d\n",e->delta());
    emit sliderAction(e->delta());
#else
    if (e->modifiers() & Qt::AltModifier)
    {
        // Some platforms turn Alt+wheel into a horizontal scroll: take either axis
        QPoint d = e->angleDelta();
        int delta = d.y() ? d.y() : d.x();
        wheelZoomAccum += delta;
        while (wheelZoomAccum >= 120)
        {
            wheelZoomAccum -= 120;
            zoomIn();
        }
        while (wheelZoomAccum <= -120)
        {
            wheelZoomAccum += 120;
            zoomOut();
        }
        e->accept();
        return;
    }
    wheelZoomAccum = 0;
    emit sliderAction(e->angleDelta().ry());
#endif
}
//EOF
