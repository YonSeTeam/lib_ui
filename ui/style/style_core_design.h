// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include <QtCore/QtGlobal>

namespace style {

enum class Design : uchar {
	Classic,
	Material,
};

// The design is chosen once, before StartManager().
// Generated style values depend on it, so later calls are ignored.
void SetDesign(Design design);
[[nodiscard]] Design CurrentDesign();
[[nodiscard]] bool IsMaterial();

namespace internal {

void LockDesign();

} // namespace internal
} // namespace style
