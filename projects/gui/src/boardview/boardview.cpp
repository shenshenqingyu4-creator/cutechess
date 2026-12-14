/*
    This file is part of Cute Chess.
    Copyright (C) 2008-2018 Cute Chess authors

    Cute Chess is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    Cute Chess is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Cute Chess.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "boardview.h"
#include "boardscene.h"
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>
#include <QTouchEvent>
#include <QApplication>
#include <QLineF>

BoardView::BoardView(QGraphicsScene* scene, QWidget* parent)
	: QGraphicsView(scene, parent),
	  m_initialized(false),
	  m_resizeTimer(new QTimer(this)),
	  m_longPressTimer(new QTimer(this)),
	  m_touchPending(false),
	  m_touchDragging(false)
{
	setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setRenderHint(QPainter::Antialiasing);
	setMouseTracking(true);
	viewport()->setAttribute(Qt::WA_AcceptTouchEvents);

	// Android: require a deliberate press-and-hold before starting a drag.
	m_longPressTimer->setSingleShot(true);
	m_longPressTimer->setInterval(450);
	connect(m_longPressTimer, &QTimer::timeout, this, [this]() {
		if (!m_touchPending)
			return;

		BoardScene* boardScene = qobject_cast<BoardScene*>(this->scene());
		if (boardScene != nullptr
		&& boardScene->beginTouchMove(mapToScene(m_touchStartPos.toPoint())))
		{
			m_touchPending = false;
			m_touchDragging = true;
			boardScene->updateTouchMove(mapToScene(m_touchCurrentPos.toPoint()));
		}
	});

	QSizePolicy sp(sizePolicy());
	sp.setHeightForWidth(true);
	setSizePolicy(sp);

	m_resizeTimer->setSingleShot(true);
	m_resizeTimer->setInterval(300);

	connect(m_resizeTimer, SIGNAL(timeout()),
		this, SLOT(fitToRect()));
	connect(scene, SIGNAL(sceneRectChanged(QRectF)),
		this, SLOT(onSceneRectChanged()));
}

bool BoardView::viewportEvent(QEvent* event)
{
	BoardScene* boardScene = qobject_cast<BoardScene*>(this->scene());
	if (boardScene != nullptr)
	{
		switch (event->type())
		{
		case QEvent::TouchBegin:
		{
			auto* touch = static_cast<QTouchEvent*>(event);
			if (!touch->points().isEmpty())
			{
				m_touchStartPos = touch->points().first().position();
				m_touchCurrentPos = m_touchStartPos;
				m_touchPending = true;
				m_touchDragging = false;
				m_longPressTimer->start();
			}
			event->accept();
			return true;
		}
		case QEvent::TouchUpdate:
		{
			auto* touch = static_cast<QTouchEvent*>(event);
			if (!touch->points().isEmpty())
			{
				m_touchCurrentPos = touch->points().first().position();
				// Compare in viewport pixels, not transformed scene coordinates.
				if (m_touchPending
				&& QLineF(m_touchStartPos, m_touchCurrentPos).length()
					> QApplication::startDragDistance())
				{
					m_longPressTimer->stop();
					m_touchPending = false;
				}
				if (m_touchDragging)
					boardScene->updateTouchMove(
						mapToScene(m_touchCurrentPos.toPoint()));
			}
			event->accept();
			return true;
		}
		case QEvent::TouchEnd:
		{
			auto* touch = static_cast<QTouchEvent*>(event);
			m_longPressTimer->stop();
			if (m_touchDragging)
			{
				if (!touch->points().isEmpty())
					m_touchCurrentPos = touch->points().first().position();
				boardScene->endTouchMove(
					mapToScene(m_touchCurrentPos.toPoint()));
			}
			m_touchPending = false;
			m_touchDragging = false;
			event->accept();
			return true;
		}
		case QEvent::TouchCancel:
			m_longPressTimer->stop();
			if (m_touchDragging)
				boardScene->cancelTouchMove();
			m_touchPending = false;
			m_touchDragging = false;
			event->accept();
			return true;
		default:
			break;
		}
	}
	return QGraphicsView::viewportEvent(event);
}

QSize BoardView::sizeHint() const
{
	QSize size(sceneRect().size().toSize());
	if (!size.isEmpty())
		return size;

	return QSize(200, 200);
}

int BoardView::heightForWidth(int width) const
{
	QSizeF size(sceneRect().size());
	if (!size.isEmpty())
	{
		qreal ar = size.width() / size.height();
		return width / ar;
	}

	return width;
}

void BoardView::resizeEvent(QResizeEvent* event)
{
	QGraphicsView::resizeEvent(event);
	if (!m_initialized)
		return;

	// Do not stretch a cached, low-resolution board snapshot while resizing.
	// Keep the live scene visible and apply the final fit once the resize settles.
	m_resizeTimer->start();
}

void BoardView::fitToRect()
{
	m_initialized = true;
	fitInView(sceneRect(), Qt::KeepAspectRatio);
}

void BoardView::onSceneRectChanged()
{
	updateGeometry();
	fitToRect();
}
