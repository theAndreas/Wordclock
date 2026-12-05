// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of CommunicationError.
 */

#include "CommunicationError.h"

// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
char const kCommunicationErrorGroup[] PROGMEM = "communication";

utl::ErrorTable<CommunicationError> const kCommunicationErrors PROGMEM{kCommunicationErrorGroup};
