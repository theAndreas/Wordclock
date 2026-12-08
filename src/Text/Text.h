// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The text output: draws characters and scrolls text over the display in several fonts.
 */

#ifndef WORDCLOCK_SRC_TEXT_TEXT_H_
#define WORDCLOCK_SRC_TEXT_TEXT_H_

#include <stdint.h>

#include "Arduino.h"
#include "Display.h"
#include "FontCourierNew7x10.h"
#include "FontCourierNew7x9.h"
#include "FontLucidaSans9x10.h"
#include "FontSprite5x8.h"
#include "FontTahoma10x10.h"
#include "utl/null_character.h"
#include "utl/result.h"
#include "utl/status.h"

// The configuration: what a build chooses, which CLAUDE.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*! \brief The scheduler ticks between two calls of Text::Task() to start with: 1, every tick. */
#define TEXT_TASK_CYCLE_INIT_VALUE 1u
#define TEXT_SUPPORT_FONT_5X8 1   /*!< 1 builds in FontSprite5x8. */
#define TEXT_SUPPORT_FONT_7X9 1   /*!< 1 builds in FontCourierNew7x9. */
#define TEXT_SUPPORT_FONT_7X10 1  /*!< 1 builds in FontCourierNew7x10. */
#define TEXT_SUPPORT_FONT_9X10 1  /*!< 1 builds in FontLucidaSans9x10. */
#define TEXT_SUPPORT_FONT_10X10 1 /*!< 1 builds in FontTahoma10x10. */
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The text output: draws a character in a font at a place of the display, or shifts a
 *        character or a text in from the right, one column per Task().
 *
 * It writes the pixels of Display and leaves showing them to Show(), or to Task() when it is
 * asked to. Each font has a glyph for the ASCII codes 32 to 127, for the umlauts of Latin-1
 * 0xC4, 0xD6, 0xDC, 0xE4, 0xF6 and 0xFC, and for the degree sign, Latin-1 0xB0.
 *
 * The TEXT_SUPPORT_FONT macros say which fonts are built in. A font of FontType that is not built
 * in draws nothing: SetChar() returns TextError::kFontNotBuiltIn for it, and the font getters
 * return 0 or kOrientationNone.
 */
class Text {
 public:
  /*! \brief What the text output is doing. */
  enum class StateType : uint8_t {
    kIdle,      /*!< Nothing: Task() does nothing. */
    kTextShift, /*!< Shifting a text in, started by SetTextWithShift(). */
    kCharShift  /*!< Shifting one character in, started by SetCharWithShift(). */
  };

  /*! \brief Whether a shift has a character coming in. */
  enum class ShiftStateType : uint8_t {
    kIdle, /*!< No character is coming in; the next step of a text loads one. */
    kBusy  /*!< A character is coming in. */
  };

  /*! \brief The fonts the text output draws in. */
  enum class FontType : uint8_t {
    kFont5x8,      /*!< FontSprite5x8, 5 columns by 8 rows. */
    kFont7x9,      /*!< FontCourierNew7x9, 7 columns by 9 rows. */
    kFont7x10,     /*!< FontCourierNew7x10, 7 columns by 10 rows. */
    kFont9x10,     /*!< FontLucidaSans9x10, 9 columns by 10 rows. */
    kFont10x10,    /*!< FontTahoma10x10, 10 columns by 10 rows. */
    kNumberOfFonts /*!< The number of fonts, not a font. */
  };

  /*! \brief The number of fonts of FontType, as a number. */
  static constexpr uint8_t kNumberOfFonts{static_cast<uint8_t>(FontType::kNumberOfFonts)};

  /*! \brief How far a shift has come: the text, the character coming in and its columns. */
  struct ShiftType {
    char const* text;   /*!< The rest of the text, from the next character to load. */
    FontType font;      /*!< The font the shift draws in. */
    char character;     /*!< The character coming in. */
    uint8_t char_width; /*!< The width of its glyph in columns. */
    /*
     * Whole bytes, where the two used to share one as seven bits and one: GCC's -Wconversion
     * reports every assignment to a bit field narrower than the value, a cast included, and
     * what the field saved was one byte of the one Text object.
     */
    uint8_t counter;      /*!< The columns of the glyph still to come in. */
    ShiftStateType state; /*!< Whether a character is coming in. */
  };

 private:
  // The first glyph of every table is the space, which is what a character with no glyph
  // of its own is drawn as.
  static constexpr uint8_t kSpaceFontIndex{0u};
  // The ASCII codes with a glyph, which sit at the start of every table from the space on.
  static constexpr uint8_t kAsciiCharMin{32u};
  static constexpr uint8_t kAsciiCharMax{127u};
  ShiftType shift_;
  uint8_t task_cycle_{TEXT_TASK_CYCLE_INIT_VALUE};
  StateType state_{StateType::kIdle};

  constexpr Text()
      : shift_{nullptr, FontType::kFont10x10, utl::kNullCharacter, 0, 0, ShiftStateType::kIdle} {}
  ~Text() = default;

  /*
   * Each of these four had a twin that differed in nothing a reader sees - it dropped the
   * answer instead of passing it on - and calling the wrong one of the pair from the wrong
   * place cost bounds checks and looked right. That happened once, in SetChar()'s 9x10
   * branch. There is one of each now, so the mistake has nowhere left to happen, and the
   * [[nodiscard]] that used to police it is gone with the twins.
   */
  // The glyph at `font_index` of `font`, drawn with its top left corner at `column` and `row`.
  utl::Status SetFontIndex(uint8_t column, uint8_t row, uint8_t font_index, FontType font);
  // The same for one font, of rows or of columns.
  template <typename FontClass>
  utl::Status SetFontIndexHorizontal(uint8_t column, uint8_t row, uint8_t font_index);
  template <typename FontClass>
  utl::Status SetFontIndexVertical(uint8_t column, uint8_t row, uint8_t font_index);
  template <typename RowType, uint8_t RowsSize>
  void SetCharFontHorizontal(uint8_t column, uint8_t row,
                             FontCharHorizontal<RowType, RowsSize> const& font_char);
  template <typename RowType>
  static void SetCharRow(RowType char_row, uint8_t column, uint8_t row_abs, uint8_t font_width);

  template <typename ColumnType, uint8_t ColumnsSize>
  utl::Status SetCharFontVertical(uint8_t column, uint8_t row,
                                  FontCharVertical<ColumnType, ColumnsSize> const& font_char,
                                  uint8_t font_height);
  template <typename ColumnType>
  static void SetCharColumn(ColumnType char_column, uint8_t column_abs, uint8_t row,
                            uint8_t font_height);

  /*
   * The same once more: this used to have a twin answering the space's index for a character
   * without a glyph. The one caller that wants the space, GetFontCharWidth(), says so itself.
   */
  static utl::Result<uint8_t> ConvertCharToFontIndex(char character);
  // The width of the glyph at `font_index` of `FontClass`, or 0 if there is none.
  template <typename FontClass>
  static uint8_t GetCharWidth(uint8_t font_index);
  void StringShiftTask();
  void CharShiftTask();
  static uint8_t GetColumnCenter(FontType font) {
    return (DISPLAY_NUMBER_OF_COLUMNS / 2u) - (GetFontWidth(font) / 2u);
  }
  static uint8_t GetRowCenter(FontType font) {
    return (DISPLAY_NUMBER_OF_ROWS / 2u) - (GetFontHeight(font) / 2u);
  }

 public:
  /*! \brief Returns the one text output. */
  static Text& GetInstance() {
    static Text singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Text(Text const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Text& operator=(Text const&) = delete;

  /*! \brief Returns what the text output is doing. */
  [[nodiscard]] StateType GetState() const { return state_; }

  /*! \brief Returns the scheduler ticks between two calls of Task(). */
  [[nodiscard]] uint8_t GetTaskCycle() const { return task_cycle_; }

  /*!
   * \brief Returns the font of the shift, the one SetTextWithShift() without a font draws in.
   *
   * It is the font the last of SetFontShift(), SetCharWithShift() and SetTextWithShift() was
   * given, and FontType::kFont10x10 before any of them.
   */
  [[nodiscard]] FontType GetFontShift() const { return shift_.font; }

  /*!
   * \brief Sets the scheduler ticks between two calls of Task().
   *
   * \param[in] cycle The ticks; at 0 the scheduler does not call Task().
   */
  void SetTaskCycle(uint8_t cycle) { task_cycle_ = cycle; }

  /*!
   * \brief Sets the font of the shift, the one SetTextWithShift() without a font draws in.
   *
   * A shift that runs draws its next columns in it.
   *
   * \param[in] font The font; one that IsFontValid() refuses leaves the font as it was.
   */
  void SetFontShift(FontType font) {
    if (IsFontValid(font)) {
      shift_.font = font;
    }
  }

  /*!
   * \brief Returns whether `font` is one of FontType's fonts.
   *
   * It does not say whether the font is built in; see the TEXT_SUPPORT_FONT macros.
   *
   * \param[in] font The font.
   * \return True if `font` lies below FontType::kNumberOfFonts.
   */
  static bool IsFontValid(FontType font) { return font < FontType::kNumberOfFonts; }

  /*!
   * \brief Has the display show what is drawn, through Display::Show().
   *
   * \return What Display::Show() returns.
   */
  static utl::Status Show() { return Display::GetInstance().Show(); }

  /*!
   * \brief Takes one step of the shift that runs; does nothing while the text output is idle.
   *
   * A step moves the whole display one column to the left, through
   * transformation::ShiftLeft(), so that what it showed leaves at the left and the column at the
   * right is turned off. It then draws the character coming in one column further in from the
   * right edge. The character stands in the rows that centre its font on the display: its top
   * row is DISPLAY_NUMBER_OF_ROWS / 2 - the font's height / 2, each halved rounding down.
   *
   * A character whose glyph is n columns wide takes n steps to stand whole at the right edge
   * and one more that leaves a dark column after it. A shift of one character is idle after
   * that. A text goes on with its next character in the step after, and after its last
   * character it takes one step more, so two dark columns follow it, before it is idle. A
   * character without a glyph is shifted in as a space.
   *
   * \param[in] show True to call Display::Show() after a step; the scheduler passes true.
   */
  void Task(bool show = false);

  /*! \brief Ends the shift that runs, leaving the display as it stands. */
  void Stop();

  /*!
   * \brief Draws `character` in `font` with the glyph's top-left pixel at `column` and `row`.
   *
   * It writes every pixel of the glyph's box, the glyph's width by the font's height, the dark
   * ones as well as the lit ones, and leaves the pixels around the box as they were. The part of
   * the box right of the last column or below the last row is left out. It only writes the
   * pixels; Show() has them shown.
   *
   * \param[in] column The column of the glyph's left edge, counted from 0 at the left.
   * \param[in] row The row of the glyph's top edge, counted from 0 at the top.
   * \param[in] character The character: an ASCII code from 32 to 127, an umlaut or the degree sign
   *                      of Latin-1.
   * \param[in] font The font.
   * \return Ok, or TextError::kNoGlyph if `character` has no glyph or TextError::kFontNotBuiltIn if
   *         `font` is not built in; the display is then left as it was.
   */
  utl::Status SetChar(uint8_t column, uint8_t row, char character, FontType font);

  /*!
   * \brief Starts shifting `character` in from the right, in `font`.
   *
   * Task() takes the steps; GetState() returns kCharShift until the character stands whole at
   * the right edge with a dark column after it. It ends a shift that runs, where it stands.
   *
   * `font` becomes the font of the shift as it is given, unlike in SetFontShift(). A font that
   * is not built in has no glyph width, so the shift then only moves the display one column.
   *
   * \param[in] character The character to shift in.
   * \param[in] font The font to draw it in.
   */
  void SetCharWithShift(char character, FontType font);

  /*!
   * \brief Starts shifting `text` in from the right, character by character, in `font`.
   *
   * Task() takes the steps; GetState() returns kTextShift until the last character has come in
   * and two dark columns after it. It ends a shift that runs, where it stands.
   *
   * `font` becomes the font of the shift as it is given, unlike in SetFontShift().
   *
   * \param[in] text The text, ended by a null character.
   * \param[in] font The font to draw it in.
   * \warning The text output keeps the pointer, not a copy: `text` must stay as it is until
   *          GetState() returns kIdle or Stop() ends the shift.
   */
  void SetTextWithShift(char const* text, FontType font);

  /*!
   * \brief Starts shifting `text` in from the right, in the font GetFontShift() returns.
   *
   * Otherwise as SetTextWithShift(const char*, FontType).
   *
   * \param[in] text The text, ended by a null character.
   * \warning The text output keeps the pointer, not a copy: `text` must stay as it is until
   *          GetState() returns kIdle or Stop() ends the shift.
   */
  void SetTextWithShift(char const* text) { SetTextWithShift(text, shift_.font); }

  /*!
   * \brief Returns the height of `font` in rows.
   *
   * \param[in] font The font.
   * \return The height, such as 8 for kFont5x8, or 0 if `font` is not built in.
   */
  static uint8_t GetFontHeight(FontType font);

  /*!
   * \brief Returns the width of `font` in columns.
   *
   * \param[in] font The font.
   * \return The width, such as 5 for kFont5x8, or 0 if `font` is not built in.
   */
  static uint8_t GetFontWidth(FontType font);

  /*!
   * \brief Returns the width of the glyph of `character` in `font`, in columns.
   *
   * \param[in] font The font.
   * \param[in] character The character.
   * \return The width; the space's for a character without a glyph, and 0 if `font` is not built
   *         in.
   */
  static uint8_t GetFontCharWidth(FontType font, char character);

  /*!
   * \brief Returns how the table of `font` is packed.
   *
   * \param[in] font The font.
   * \return kOrientationHorizontal or kOrientationVertical, or kOrientationNone if `font` is not
   *         built in.
   */
  static Orientation GetFontOrientation(FontType font);
};

#endif  // WORDCLOCK_SRC_TEXT_TEXT_H_
