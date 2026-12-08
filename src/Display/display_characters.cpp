// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The letters on the front panel, one string per row.
 *
 * One byte per letter, so the umlauts are escapes rather than literals: \\xDC is U with an umlaut
 * and \\xD6 is O with one, in Latin-1. Written as escapes so the table cannot be changed by
 * whatever encoding an editor saves the file in, and read as Latin-1 by whoever displays it.
 *
 * This is the one table of the front panel's letters. It has to stay in step with the
 * CharacterIdType enumeration in the header, which names the same 110 positions, and with the word
 * positions in display_words.
 */

#include "Display/display_characters.h"

#include "utl/array.h"
#include "utl/flash_span.h"
#include "utl/index_error.h"
#include "utl/utility.h"

namespace display_characters {
namespace {

// The table the file block describes: one string per row, row 0 first, each with the null that
// ends it - hence the + 1.
constexpr utl::array<
    utl::array<DisplayCharactersTableElementType, DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS + 1>,
    DISPLAY_CHARACTERS_NUMBER_OF_ROWS>
    kDisplayCharactersTable PROGMEM{{{"ESKISTLF\xDCNF"},
                                     {"ZEHNZWANZIG"},
                                     {"DREIVIERTEL"},
                                     {"TGNACHVORJM"},
                                     {"HALBQZW\xD6LFP"},
                                     {"ZWEINSIEBEN"},
                                     {"KDREIRHF\xDCNF"},
                                     {"ELFNEUNVIER"},
                                     {"WACHTZEHNRS"},
                                     {"BSECHSFMUHR"}}};

/*
 * The unchecked reads: the public readers check their arguments and then call these.
 *
 * Row first, because that is how the table is written - one string per row. It used
 * to be indexed the other way round, which every caller then compensated for by
 * swapping its arguments; the two that did not compensate read past the end of the
 * table for the last column. Nothing called any of them, so nothing showed it.
 */
DisplayCharactersTableElementType GetDisplayCharactersTableElement(uint8_t column, uint8_t row) {
  return utl::flash_span<DisplayCharactersTableElementType>{kDisplayCharactersTable[row]}[column];
}
DisplayCharactersTableElementType GetDisplayCharactersTableElement(uint8_t index) {
  uint8_t column{0u};
  uint8_t row{0u};
  IndexToColumnAndRow(index, column, row);
  return GetDisplayCharactersTableElement(column, row);
}

}  // namespace

void IndexToColumnAndRow(uint8_t index, uint8_t& column, uint8_t& row) {
  column = index % DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS;
  row = index / DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS;
}

char GetCharacter(uint8_t column, uint8_t row) {
  if (!IsColumnAndRowValid(column, row)) {
    return kNoCharacter;
  }
  return GetDisplayCharactersTableElement(column, row);
}

char GetCharacter(uint8_t index) {
  if (!IsIndexValid(index)) {
    return kNoCharacter;
  }
  return GetDisplayCharactersTableElement(index);
}

char GetCharacter(CharacterIdType character_id) {
  if (!IsCharacterIdValid(character_id)) {
    return kNoCharacter;
  }
  return GetDisplayCharactersTableElement(utl::to_underlying(character_id));
}

utl::Result<char> GetCharacterAt(uint8_t column, uint8_t row) {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }
  return GetDisplayCharactersTableElement(column, row);
}

utl::Result<char> GetCharacterAt(uint8_t index) {
  if (!IsIndexValid(index)) {
    return utl::IndexError::kOutOfRange;
  }
  return GetDisplayCharactersTableElement(index);
}

utl::Result<char> GetCharacterAt(CharacterIdType character_id) {
  if (!IsCharacterIdValid(character_id)) {
    return utl::IndexError::kOutOfRange;
  }
  return GetDisplayCharactersTableElement(utl::to_underlying(character_id));
}

}  // namespace display_characters
