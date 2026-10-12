// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/style/style_core_design.h"

#include "base/debug_log.h"

namespace style {
namespace {

Design DesignValue = Design::Classic;
bool DesignLocked = false;

} // namespace

void SetDesign(Design design) {
	if (DesignLocked) {
		LOG(("Style Error: SetDesign(%1) after the styles were started, "
			"keeping %2."
			).arg(int(design)
			).arg(int(DesignValue)));
		return;
	}
	DesignValue = design;
}

Design CurrentDesign() {
	return DesignValue;
}

bool IsMaterial() {
	return (DesignValue == Design::Material);
}

namespace internal {

void LockDesign() {
	DesignLocked = true;
}

} // namespace internal
} // namespace style
