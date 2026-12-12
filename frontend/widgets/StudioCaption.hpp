// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QMouseEvent>
#ifdef _WIN32
#include <QMainWindow>
#include <QAbstractButton>
#include <QPainter>
#include <QWindow>
#include <QHBoxLayout>
namespace {
class LightButton final : public QAbstractButton {
	int action;

public:
	LightButton(int index, QWidget *parent) : QAbstractButton(parent), action(index)
	{
		setFixedSize(25, 32);
		setAccessibleName(index == 0 ? "Minimise" : index == 1 ? "Maximise or restore" : "Close");
		connect(this, &QAbstractButton::clicked, this, [this] {
			auto *w = window();
			if (action == 0) {
				w->showMinimized();
			} else if (action == 2) {
				w->close();
			} else if (w->isMaximized()) {
				w->showNormal();
			} else {
				w->showMaximized();
			}
		});
	}
	void enterEvent(QEnterEvent *) override { update(); }
	void leaveEvent(QEvent *) override { update(); }
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.translate(12, 16);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(action == 0 ? "#35d275" : action == 1 ? "#ffbd42" : "#ff605b"));
		p.drawEllipse(QPoint(0, 0), 8, 8);
		if (!underMouse()) {
			return;
		}
		p.setPen(QPen(QColor("#242424"), 1.6, Qt::SolidLine, Qt::RoundCap));
		p.setBrush(Qt::NoBrush);
		if (action == 2) {
			p.drawLine(-3, -3, 3, 3);
			p.drawLine(3, -3, -3, 3);
		} else if (action == 1 && window()->isMaximized()) {
			p.drawRect(-4, -2, 6, 6);
			p.drawPolyline(QPolygon({QPoint(-2, -4), QPoint(4, -4), QPoint(4, 2)}));
		} else {
			p.drawLine(-4, 0, 4, 0);
			if (action == 1) {
				p.drawLine(0, -4, 0, 4);
			}
		}
	}
};
class StudioCaption final : public QWidget {
public:
	QSize sizeHint() const override { return {415, 34}; }
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (watched == parentWidget() && event->type() == QEvent::Resize) {
			setGeometry(0, 0, parentWidget()->width(), 34);
		}
		return false;
	}
	StudioCaption(QWidget *parent) : QWidget(parent)
	{
		setFixedHeight(34);
		if (parent->isWindow() && qobject_cast<QMainWindow *>(parent)) {
			parent->setContentsMargins(0, 34, 0, 0);
			parent->installEventFilter(this);
			setGeometry(0, 0, parent->width(), 34);
		}
		auto *row = new QHBoxLayout(this);
		row->setContentsMargins(0, 0, 8, 0);
		row->setSpacing(0);
		row->addStretch();
		for (int i = 0; i < 3; i++) {
			row->addWidget(new LightButton(i, this));
		}
		connect(window(), &QWidget::windowTitleChanged, this, [this] { update(); });
	}
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setPen(palette().windowText().color());
		p.drawText(rect().adjusted(6, 0, -90, 0), Qt::AlignVCenter | Qt::AlignLeft,
			   fontMetrics().elidedText(window()->windowTitle(), Qt::ElideRight, width() - 96));
	}
	void mousePressEvent(QMouseEvent *e) override
	{
		if (e->button() == Qt::LeftButton) {
			window()->windowHandle()->startSystemMove();
		}
	}
	void mouseDoubleClickEvent(QMouseEvent *e) override
	{
		if (e->button() == Qt::LeftButton) {
			if (window()->isMaximized()) {
				window()->showNormal();
			} else {
				window()->showMaximized();
			}
		}
	}
};
} // namespace
#endif
