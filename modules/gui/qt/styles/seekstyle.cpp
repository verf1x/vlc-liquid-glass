/*****************************************************************************
 * seekstyle.cpp : Seek slider style
 ****************************************************************************
 * Copyright (C) 2011-2012 VLC authors and VideoLAN
 *
 * Authors: Ludovic Fauvet <etix@videolan.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#include "seekstyle.hpp"
#include "util/input_slider.hpp"
#include "adapters/seekpoints.hpp"

#include <QProxyStyle>
#include <QStyleFactory>
#include <QStyleOptionSlider>
#include <QPainter>
#include <QDebug>

#define RADIUS 3
#define CHAPTERSSPOTSIZE 3

SeekStyle::SeekStyleOption::SeekStyleOption()
    : QStyleOptionSlider(), buffering( 1.0 ), length(0), animate(false), animationopacity( 1.0 ),
      animationloading(0.0)
{

}

SeekStyle::SeekStyle() : QProxyStyle( QStyleFactory::create( QLatin1String("Windows") ) )
{

}

int SeekStyle::pixelMetric( PixelMetric metric, const QStyleOption *option, const QWidget *widget ) const
{
    const QStyleOptionSlider *slider;

    if ( widget && ( slider = qstyleoption_cast<const QStyleOptionSlider *>( option ) ) )
    {
        switch( metric )
        {
        case QStyle::PM_SliderThickness:
        case QStyle::PM_SliderLength:
            return widget->minimumSize().height();
        default:
            break;
        }
    }

    return QProxyStyle::pixelMetric( metric, option, widget );
}

void SeekStyle::drawComplexControl( ComplexControl cc, const QStyleOptionComplex *option, QPainter *painter, const QWidget *widget ) const
{
    auto opt=qstyleoption_cast<const SeekStyleOption *>(option);
    if(cc!=CC_Slider||!opt||!widget){
        QProxyStyle::drawComplexControl(cc,option,painter,widget);
        return;
    }
    const double inset=pixelMetric(PM_SliderLength,option,widget)*.5;
    const double width=widget->width()-2*inset, y=widget->height()*.5;
    if(width<1)return;
    const double fraction=qBound(0.,double(opt->sliderPosition-opt->minimum)/qMax(1,opt->maximum-opt->minimum),1.);
    const bool enabled=opt->state & State_Enabled;
    const bool hover=opt->state & State_MouseOver;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    auto segment=[&](double start,double end,QColor col){
        if(end<=start)return;
        painter->setPen(QPen(col,hover?5.:4.,Qt::SolidLine,Qt::RoundCap));
        painter->drawLine(QPointF(inset+start*width,y),QPointF(inset+end*width,y));
    };
    segment(0,1,QColor(255,255,255,73));
    if(opt->buffering>0&&opt->buffering<1)segment(0,opt->buffering,QColor(255,215,164,132));
    if(opt->buffering==0&&opt->animationloading>0){
        double x=opt->animationloading*5./6.;
        segment(x,x+1./6.,QColor(255,215,164,164));
    }
    if(enabled)segment(0,fraction,Qt::white);
    painter->setPen(Qt::NoPen);
    if(opt->length>0){
        painter->setBrush(QColor(20,19,24,160));
        for(auto time:opt->points){
            double f=time/1000000./opt->length;
            if(f>0&&f<1)painter->drawEllipse(QPointF(inset+width*f,y),1.4,1.4);
        }
    }
    if(enabled){
        double r=hover?5.5:4.5;
        QPointF pos(inset+fraction*width,y);
        painter->setBrush(QColor(0,0,0,48));
        painter->drawEllipse(pos+QPointF(0,.8),r+.7,r+.7);
        painter->setBrush(Qt::white);
        painter->drawEllipse(pos,r,r);
    }
    painter->restore();
}
