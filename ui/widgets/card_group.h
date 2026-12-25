// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/rp_widget.h"
#include "ui/style/style_core.h"

#include <QtCore/QPointer>
#include <QtGui/QPainterPath>

#include <memory>
#include <vector>

class QImage;
class QPainter;

namespace Ui {

template <typename Widget>
class SlideWrap;

enum class CardSegment : uchar {
	None,
	Single,
	Top,
	Middle,
	Bottom,
};

struct CardStyle {
	int horizontalMargin = 0;
	int outerRadius = 0;
	int innerRadius = 0;
	int rowGap = 0;
	const style::color *bg = nullptr;
	const style::color *bgOver = nullptr;
};

struct CardVisibilityOwner {
	not_null<RpWidget*> widget;
	SlideWrap<RpWidget> *slide = nullptr;
};

[[nodiscard]] QRect CardSegmentRect(
	const QRect &bounds,
	CardSegment segment,
	const CardStyle &st);

[[nodiscard]] QPainterPath CardSegmentPath(
	const QRectF &rect,
	CardSegment segment,
	float64 outerRadius,
	float64 innerRadius);

[[nodiscard]] QImage CardSegmentRippleMask(
	QSize size,
	const QRect &cardRect,
	CardSegment segment,
	float64 outerRadius,
	float64 innerRadius);

void PaintCardSegment(
	QPainter &p,
	const QRect &bounds,
	CardSegment segment,
	const CardStyle &st,
	bool over);

class CardGroup final {
public:
	CardGroup();
	~CardGroup();

	void add(
		not_null<RpWidget*> row,
		Fn<void(CardSegment)> apply,
		std::vector<CardVisibilityOwner> owners = {});

	void add(
		not_null<RpWidget*> row,
		Fn<void(CardSegment)> apply,
		SlideWrap<RpWidget> *slide);

	void refresh();

private:
	struct State;

	std::shared_ptr<State> _state;

};

} // namespace Ui
