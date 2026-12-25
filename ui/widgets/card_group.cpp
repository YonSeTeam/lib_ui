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
namespace {

constexpr auto kCardSegmentPathCacheLimit = 32;

struct CardSegmentPathKey {
	QRectF rect;
	CardSegment segment = CardSegment::None;
	float64 outerRadius = 0.;
	float64 innerRadius = 0.;

	friend bool operator==(
		const CardSegmentPathKey &,
		const CardSegmentPathKey &) = default;
};

[[nodiscard]] QPainterPath BuildCardSegmentPath(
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

[[nodiscard]] const QPainterPath &CachedCardSegmentPath(
		const QRectF &rect,
		CardSegment segment,
		float64 outerRadius,
		float64 innerRadius) {
	static const auto kEmpty = QPainterPath();
	if (rect.isEmpty()) {
		return kEmpty;
	}
	const auto key = CardSegmentPathKey{
		.rect = rect,
		.segment = segment,
		.outerRadius = outerRadius,
		.innerRadius = innerRadius,
	};
	struct CacheEntry {
		CardSegmentPathKey key;
		QPainterPath path;
	};
	static auto Cache = std::vector<CacheEntry>();
	for (auto i = Cache.begin(); i != Cache.end(); ++i) {
		if (i->key == key) {
			if (i != Cache.begin()) {
				std::rotate(Cache.begin(), i, i + 1);
			}
			return Cache.front().path;
		}
	}
	auto path = BuildCardSegmentPath(rect, segment, outerRadius, innerRadius);
	if (Cache.size() >= kCardSegmentPathCacheLimit) {
		Cache.pop_back();
	}
	Cache.insert(Cache.begin(), CacheEntry{ key, std::move(path) });
	return Cache.front().path;
}

} // namespace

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
	return CachedCardSegmentPath(rect, segment, outerRadius, innerRadius);
}

QImage CardSegmentRippleMask(
		QSize size,
		const QRect &cardRect,
		CardSegment segment,
		float64 outerRadius,
		float64 innerRadius) {
	return RippleAnimation::MaskByDrawer(size, false, [&](QPainter &p) {
		p.drawPath(CachedCardSegmentPath(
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
	p.drawPath(CachedCardSegmentPath(
		QRectF(cardRect),
		segment,
		st.outerRadius,
		st.innerRadius));
}

struct CardGroup::State final {
	struct Owner {
		QPointer<RpWidget> widget;
		SlideWrap<RpWidget> *slide = nullptr;
		bool dead = false;
	};
	struct Entry {
		QPointer<RpWidget> row;
		Fn<void(CardSegment)> apply;
		std::vector<Owner> owners;
		CardSegment segment = CardSegment::None;
		rpl::lifetime lifetime;
		bool dead = false;
	};

	[[nodiscard]] bool isVisible(const Entry &entry) const;
	void refresh();

	std::vector<std::shared_ptr<Entry>> entries;
	bool refreshing = false;
	bool refreshAgain = false;

};

bool CardGroup::State::isVisible(const Entry &entry) const {
	if (entry.dead || !entry.row || entry.row->isHidden()) {
		return false;
	}
	for (const auto &owner : entry.owners) {
		if (owner.dead) {
			return false;
		}
		const auto widget = owner.widget.data();
		if (!widget || widget->isHidden()) {
			return false;
		}
		if (owner.slide) {
			if (!owner.slide->toggled()
				&& (!owner.slide->animating() || owner.slide->height() <= 0)) {
				return false;
			}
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
				[](const std::shared_ptr<Entry> &entry) {
					return !entry || entry->dead || !entry->row;
				}),
			entries.end());

		const auto snapshot = entries;
		auto visible = std::vector<Entry*>();
		visible.reserve(snapshot.size());
		for (const auto &entry : snapshot) {
			if (!entry || entry->dead || !entry->row) {
				continue;
			}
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
			if (!entry.dead && entry.row && entry.segment != next) {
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

	auto entry = std::make_shared<State::Entry>();
	entry->row = row.get();
	entry->apply = std::move(apply);
	entry->owners.reserve(owners.size());

	const auto weak = std::weak_ptr<State>(_state);
	const auto weakEntry = std::weak_ptr<State::Entry>(entry);
	const auto trigger = [weak] {
		if (const auto strong = weak.lock()) {
			strong->refresh();
		}
	};

	row->shownValue() | rpl::skip(1) | rpl::on_next(trigger, entry->lifetime);
	row->lifetime().add([weak, weakEntry] {
		if (const auto locked = weakEntry.lock()) {
			locked->dead = true;
			locked->row = nullptr;
			locked->lifetime.destroy();
			if (const auto strong = weak.lock()) {
				strong->refresh();
			}
		}
	});

	for (const auto &owner : owners) {
		const auto ownerIndex = entry->owners.size();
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
		owner.widget->lifetime().add([weak, weakEntry, ownerIndex] {
			if (const auto locked = weakEntry.lock()) {
				if (ownerIndex < locked->owners.size()) {
					auto &entryOwner = locked->owners[ownerIndex];
					entryOwner.dead = true;
					entryOwner.widget = nullptr;
					entryOwner.slide = nullptr;
				}
				if (const auto strong = weak.lock()) {
					strong->refresh();
				}
			}
		});
	}

	const auto state = _state;
	state->entries.push_back(std::move(entry));
	state->refresh();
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
	const auto state = _state;
	state->refresh();
}

} // namespace Ui
