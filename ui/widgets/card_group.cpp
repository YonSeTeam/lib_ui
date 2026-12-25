// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/widgets/card_group.h"

#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "ui/wrap/slide_wrap.h"
#include "styles/palette.h"

#include <QtGui/QImage>

#include <algorithm>

namespace Ui {

QRect CardSegmentRect(
		const QRect &bounds,
		CardSegment segment,
		const CardStyle &st) {
	if (segment == CardSegment::None || bounds.isEmpty()) {
		return bounds;
	}
	const auto hasAbove = (segment == CardSegment::Middle)
		|| (segment == CardSegment::Bottom);
	const auto hasBelow = (segment == CardSegment::Top)
		|| (segment == CardSegment::Middle);
	const auto topGap = hasAbove ? (st.rowGap / 2) : 0;
	const auto bottomGap = hasBelow ? (st.rowGap - (st.rowGap / 2)) : 0;
	return bounds.marginsRemoved(QMargins(
		st.horizontalMargin,
		topGap,
		st.horizontalMargin,
		bottomGap));
}

QPainterPath CardSegmentPath(
		const QRectF &rect,
		CardSegment segment,
		float64 outerRadius,
		float64 innerRadius) {
	auto path = QPainterPath();
	if (rect.isEmpty()) {
		return path;
	}
	if (segment == CardSegment::None) {
		path.addRect(rect);
		return path;
	}
	const auto maxR = std::min(rect.width(), rect.height()) / 2.;
	const auto outer = std::clamp(outerRadius, 0., maxR);
	const auto inner = std::clamp(innerRadius, 0., maxR);
	const auto topR = (segment == CardSegment::Single
			|| segment == CardSegment::Top)
		? outer
		: inner;
	const auto bottomR = (segment == CardSegment::Single
			|| segment == CardSegment::Bottom)
		? outer
		: inner;
	if (topR == bottomR) {
		path.addRoundedRect(rect, topR, topR);
		return path;
	}
	const auto x = rect.x();
	const auto y = rect.y();
	const auto w = rect.width();
	const auto h = rect.height();
	path.moveTo(x + topR, y);
	path.lineTo(x + w - topR, y);
	if (topR > 0.) {
		path.arcTo(x + w - 2. * topR, y, 2. * topR, 2. * topR, 90., -90.);
	}
	path.lineTo(x + w, y + h - bottomR);
	if (bottomR > 0.) {
		path.arcTo(
			x + w - 2. * bottomR,
			y + h - 2. * bottomR,
			2. * bottomR,
			2. * bottomR,
			0.,
			-90.);
	}
	path.lineTo(x + bottomR, y + h);
	if (bottomR > 0.) {
		path.arcTo(
			x,
			y + h - 2. * bottomR,
			2. * bottomR,
			2. * bottomR,
			270.,
			-90.);
	}
	path.lineTo(x, y + topR);
	if (topR > 0.) {
		path.arcTo(x, y, 2. * topR, 2. * topR, 180., -90.);
	}
	path.closeSubpath();
	return path;
}

QImage CardSegmentRippleMask(
		QSize size,
		const QRect &cardRect,
		CardSegment segment,
		float64 outerRadius,
		float64 innerRadius) {
	return RippleAnimation::MaskByDrawer(size, false, [&](QPainter &p) {
		p.drawPath(CardSegmentPath(
			QRectF(cardRect),
			segment,
			outerRadius,
			innerRadius));
	});
}

void PaintCardSegment(
		QPainter &p,
		const QRect &bounds,
		CardSegment segment,
		const CardStyle &st,
		bool over) {
	const auto cardRect = CardSegmentRect(bounds, segment, st);
	if (cardRect.isEmpty()) {
		return;
	}
	const auto &bg = over
		? (st.bgOver ? *st.bgOver : st::windowBgRipple)
		: (st.bg ? *st.bg : st::windowBgOver);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(bg);
	p.drawPath(CardSegmentPath(
		QRectF(cardRect),
		segment,
		st.outerRadius,
		st.innerRadius));
}

struct CardGroup::State final {
	struct Owner {
		QPointer<RpWidget> widget;
		SlideWrap<RpWidget> *slide = nullptr;
	};
	struct Entry {
		QPointer<RpWidget> row;
		Fn<void(CardSegment)> apply;
		std::vector<Owner> owners;
		CardSegment segment = CardSegment::None;
		rpl::lifetime lifetime;
	};

	[[nodiscard]] bool isVisible(const Entry &entry) const;
	void refresh();

	std::vector<std::unique_ptr<Entry>> entries;
	bool refreshing = false;
	bool refreshAgain = false;

};

bool CardGroup::State::isVisible(const Entry &entry) const {
	if (!entry.row || entry.row->isHidden()) {
		return false;
	}
	for (const auto &owner : entry.owners) {
		const auto widget = owner.widget.data();
		if (!widget) {
			return false;
		}
		if (owner.slide) {
			if (!owner.slide->toggled()
				&& (!owner.slide->animating() || owner.slide->height() <= 0)) {
				return false;
			}
		} else if (widget->isHidden()) {
			return false;
		}
	}
	return true;
}

void CardGroup::State::refresh() {
	if (refreshing) {
		refreshAgain = true;
		return;
	}
	refreshing = true;
	const auto guard = gsl::finally([&] { refreshing = false; });
	do {
		refreshAgain = false;
		entries.erase(
			std::remove_if(
				entries.begin(),
				entries.end(),
				[](const std::unique_ptr<Entry> &entry) {
					return !entry || !entry->row;
				}),
			entries.end());

		auto visible = std::vector<Entry*>();
		visible.reserve(entries.size());
		for (const auto &entry : entries) {
			if (isVisible(*entry)) {
				visible.push_back(entry.get());
			} else if (entry->segment != CardSegment::None) {
				entry->segment = CardSegment::None;
				entry->apply(CardSegment::None);
			}
		}

		const auto count = int(visible.size());
		for (auto i = 0; i != count; ++i) {
			const auto next = (count == 1)
				? CardSegment::Single
				: (i == 0)
				? CardSegment::Top
				: (i + 1 == count)
				? CardSegment::Bottom
				: CardSegment::Middle;
			auto &entry = *visible[i];
			if (entry.segment != next) {
				entry.segment = next;
				entry.apply(next);
			}
		}
	} while (refreshAgain);
}

CardGroup::CardGroup()
: _state(std::make_shared<State>()) {
}

CardGroup::~CardGroup() = default;

void CardGroup::add(
		not_null<RpWidget*> row,
		Fn<void(CardSegment)> apply,
		std::vector<CardVisibilityOwner> owners) {
	Expects(apply != nullptr);

	auto entry = std::make_unique<State::Entry>();
	entry->row = row.get();
	entry->apply = std::move(apply);
	entry->owners.reserve(owners.size());

	const auto weak = std::weak_ptr<State>(_state);
	const auto trigger = [weak] {
		if (const auto strong = weak.lock()) {
			strong->refresh();
		}
	};

	row->shownValue() | rpl::skip(1) | rpl::on_next(trigger, entry->lifetime);
	row->lifetime().add(trigger);

	for (const auto &owner : owners) {
		entry->owners.push_back({
			.widget = owner.widget.get(),
			.slide = owner.slide,
		});
		owner.widget->shownValue(
		) | rpl::skip(1) | rpl::on_next(trigger, entry->lifetime);
		owner.widget->heightValue(
		) | rpl::map([](int height) {
			return (height > 0);
		}) | rpl::distinct_until_changed(
		) | rpl::skip(1) | rpl::on_next(trigger, entry->lifetime);
		if (owner.slide) {
			owner.slide->toggledValue(
			) | rpl::skip(1) | rpl::on_next(trigger, entry->lifetime);
		}
		owner.widget->lifetime().add(trigger);
	}

	_state->entries.push_back(std::move(entry));
	_state->refresh();
}

void CardGroup::add(
		not_null<RpWidget*> row,
		Fn<void(CardSegment)> apply,
		SlideWrap<RpWidget> *slide) {
	auto owners = std::vector<CardVisibilityOwner>();
	if (slide) {
		owners.push_back({ .widget = slide, .slide = slide });
	}
	add(row, std::move(apply), std::move(owners));
}

void CardGroup::refresh() {
	_state->refresh();
}

} // namespace Ui
