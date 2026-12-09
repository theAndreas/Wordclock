// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why a web host serves nothing.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_WEBFRONTEND_WEBFRONTENDERROR_H_
#define WORDCLOCK_SRC_COMMUNICATION_WEBFRONTEND_WEBFRONTENDERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why a web host serves nothing. */
enum class WebFrontendError : uint8_t {
  kNotStarted, /*!< The server could not be started. */
  kPortTaken,  /*!< Another program holds the port. */
  kCount,      /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"web-frontend"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kWebFrontendErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a WebFrontendError, one per code, in flash. */
extern utl::ErrorTable<WebFrontendError> const kWebFrontendErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a WebFrontendError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<WebFrontendError> const& GetErrorTable(WebFrontendError) {
  return kWebFrontendErrors;
}

#endif  // WORDCLOCK_SRC_COMMUNICATION_WEBFRONTEND_WEBFRONTENDERROR_H_
