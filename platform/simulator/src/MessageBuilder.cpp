// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Puts a serial message together from a command and its options.
 */

#include "sim/MessageBuilder.h"

#include "sim/SerialShim.h"

/*! \cond */
BEGIN_EVENT_TABLE(MessageBuilder, wxDialog)
  EVT_CLOSE(MessageBuilder::OnClose)
  EVT_COMBOBOX(kIdChoiceCommand, MessageBuilder::OnCommand)
  EVT_BUTTON(kIdButtonInsert, MessageBuilder::OnInsert)
  /* All option rows share one handler; the preview does not care which of them moved. */
  EVT_COMMAND_RANGE(kIdCheckboxOptionFirst, kIdCheckboxOptionLast, wxEVT_CHECKBOX,
                    MessageBuilder::OnOptionUsed)
  EVT_COMMAND_RANGE(kIdTextOptionFirst, kIdTextOptionLast, wxEVT_TEXT,
                    MessageBuilder::OnOptionChanged)
  EVT_COMMAND_RANGE(kIdChoiceOptionFirst, kIdChoiceOptionLast, wxEVT_COMBOBOX,
                    MessageBuilder::OnOptionChanged)
END_EVENT_TABLE()
/*! \endcond */

MessageBuilder::MessageBuilder(wxWindow* parent, wxString const& title)
    : wxDialog{parent, wxID_ANY, title} {
  /*
   * Not SetSizerAndFit(): that also pins the minimum size to the height fitted here,
   * and the window then cannot shrink again when a command with fewer options is
   * picked. ShowOptionsOfSelectedCommand() sizes it instead, on every change.
   */
  SetSizer(CreateSizerAll(this));

  ShowOptionsOfSelectedCommand();
  CentreOnParent();
}

MessageBuilder::~MessageBuilder() = default;

void MessageBuilder::CreateCommandChoice(wxWindow* parent) {
  // wxCB_READONLY so it behaves as the wxChoice it replaces: pick from the list, do not
  // type into it.
  command_choice_ =
      new wxOwnerDrawnComboBox(parent, kIdChoiceCommand, wxEmptyString, wxDefaultPosition,
                               wxDefaultSize, 0, nullptr, wxCB_READONLY);
  command_choice_->SetPopupMaxHeight(kPopupMaxHeight);
  for (uint_fast8_t index{0u}; index < message_catalog::GetNumberOfCommands(); index++) {
    message_catalog::CommandType const& command = message_catalog::GetCommand(index);
    command_choice_->Append(wxString::Format(wxT("%u  %s"), command.number, command.label));
  }
  command_choice_->SetSelection(0);
}

wxBoxSizer* MessageBuilder::CreateOptionRow(wxWindow* parent, uint_fast8_t index) {
  auto* sizer_option{new wxBoxSizer(wxHORIZONTAL)};

  option_rows_[index].use = new wxCheckBox(parent, kIdCheckboxOptionFirst + index, _T(""));
  option_rows_[index].value = new wxTextCtrl(parent, kIdTextOptionFirst + index, _T(""),
                                             wxDefaultPosition, wxSize(kValueWidth, -1));
  option_rows_[index].choice = new wxOwnerDrawnComboBox(
      parent, kIdChoiceOptionFirst + index, wxEmptyString, wxDefaultPosition,
      wxSize(kChoiceWidth, -1), 0, nullptr, wxCB_READONLY);
  option_rows_[index].choice->SetPopupMaxHeight(kPopupMaxHeight);

  sizer_option->Add(option_rows_[index].use, 1, wxALIGN_CENTER_VERTICAL);
  sizer_option->Add(option_rows_[index].value, 0, wxALIGN_CENTER_VERTICAL);
  sizer_option->Add(option_rows_[index].choice, 0, wxALIGN_CENTER_VERTICAL);
  return sizer_option;
}

// wxWidgets takes its styles and sizer flags as an int of flags or'ed together, its own idiom:
// through the bit class each would go to unsigned and back.
// NOLINTBEGIN(house-bitwise-in-bit-class)
wxBoxSizer* MessageBuilder::CreateSizerAll(wxWindow* parent) {
  auto* static_box{new wxStaticBox(parent, kIdStaticBoxMessage, _T("Command"))};
  auto* sizer_all{new wxStaticBoxSizer(static_box, wxVERTICAL)};

  CreateCommandChoice(parent);
  sizer_all->Add(command_choice_, 0, wxALL | wxEXPAND, kBorder);

  /*
   * Every row is built once, for the command with the longest option list, and later
   * only shown or hidden. Creating and destroying them per selection would be the same
   * widgets over and over, with more to go wrong.
   */
  for (uint_fast8_t index{0u}; index < MESSAGE_CATALOG_MAX_NUMBER_OF_OPTIONS; index++) {
    // wxWidgets' flags are int enumerators, ORed as the library documents them.
    // NOLINTNEXTLINE(bugprone-signed-bitwise)
    sizer_all->Add(CreateOptionRow(parent, index), 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND,
                   kBorder);
  }

  auto* preview_label{new wxStaticText(parent, wxID_ANY, _T("Message"))};
  preview_ = new wxTextCtrl(parent, kIdTextCtrlPreview, _T(""), wxDefaultPosition,
                            wxSize(kPreviewWidth, -1), wxTE_READONLY);
  auto* insert{new wxButton(parent, kIdButtonInsert, wxT("&Insert"))};

  sizer_all->Add(preview_label, 0, wxLEFT | wxRIGHT, kBorder);
  sizer_all->Add(preview_, 0, wxALL | wxEXPAND, kBorder);
  // NOLINTNEXTLINE(bugprone-signed-bitwise): wxWidgets' flags, as above.
  sizer_all->Add(insert, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, kBorder);

  return sizer_all;
}
// NOLINTEND(house-bitwise-in-bit-class)

void MessageBuilder::FillOptionRow(OptionRowType const& row,
                                   message_catalog::OptionType const& option) {
  row.use->SetLabel(wxString::Format(wxT("-%c  %s"), option.short_name, option.label));

  if (option.value_names != nullptr) {
    row.choice->Clear();
    for (uint_fast8_t name{0u}; name < option.number_of_value_names; name++) {
      row.choice->Append(
          wxString::Format(wxT("%u  %s"), option.minimum + name, option.value_names[name]));
    }
    row.choice->SetSelection(0);
    return;
  }

  row.value->ChangeValue(_T(""));
  if (option.argument == message_catalog::ArgumentType::kString) {
    row.value->SetHint(_T("text"));
  } else {
    row.value->SetHint(wxString::Format(wxT("%u..%u"), option.minimum, option.maximum));
  }
}

void MessageBuilder::ShowOptionRow(message_catalog::CommandType const& command,
                                   uint_fast8_t index) {
  bool const exists = index < command.number_of_options;
  /*
   * A read-only field is answered, never sent, so it gets no row of its own. Its
   * name is still in the catalog, which is what lets the decoder put a label on it
   * when the answer comes back.
   */
  bool const used = exists && !command.options[index].read_only;
  bool const named = used && (command.options[index].value_names != nullptr);

  /*
   * Cleared for every option this command has, not only for the ones that get a row:
   * a checkbox left ticked from a previous command would otherwise put its option
   * into the message although nothing shows it.
   */
  if (exists) {
    option_rows_[index].use->SetValue(false);
  }

  if (used) {
    FillOptionRow(option_rows_[index], command.options[index]);
  }

  option_rows_[index].use->Show(used);
  option_rows_[index].value->Show(used && !named);
  option_rows_[index].choice->Show(used && named);
  /* Every row starts unticked, so every argument starts greyed out. */
  EnableOptionValue(static_cast<byte>(index), false);
}

/*
 * Brings the option rows in line with the selected command. Rows beyond the command's option
 * list are hidden. The ones in use are reset rather than left as they were, so an argument
 * typed for a different command cannot be carried over into this one under a short name that
 * happens to sit at the same position.
 */
void MessageBuilder::ShowOptionsOfSelectedCommand() {
  message_catalog::CommandType const& command = GetSelectedCommand();

  for (uint_fast8_t index{0u}; index < MESSAGE_CATALOG_MAX_NUMBER_OF_OPTIONS; index++) {
    ShowOptionRow(command, index);
  }

  /*
   * Resizes the window to the rows that are left and moves its minimum along, so it
   * follows the content in both directions. Fixing it at the height of the longest
   * option list would leave a command with one option above 360 pixels of nothing.
   */
  Layout();
  GetSizer()->SetSizeHints(this);
  UpdatePreview();
}

/*
 * Assembles the message from the selected command and its ticked options, without the newline
 * the Serial shim adds when it is sent. Same shape the parsers expect: the command number, then
 * one "-<short name><argument>" per option. A command on its own is a request for the current
 * settings, so no option needs to be ticked.
 */
wxString MessageBuilder::BuildMessage() const {
  message_catalog::CommandType const& command = GetSelectedCommand();
  wxString message = wxString::Format(wxT("%u"), command.number);

  for (uint_fast8_t index{0u}; index < command.number_of_options; index++) {
    if (!option_rows_[index].use->IsChecked()) {
      continue;
    }

    message_catalog::OptionType const& option = command.options[index];
    wxString argument;

    if (option.value_names != nullptr) {
      // The names run upwards from Minimum, so the position in the dropdown is the
      // offset from it - what goes on the wire stays the number.
      argument =
          wxString::Format(wxT("%u"), option.minimum + option_rows_[index].choice->GetSelection());
    } else {
      argument = option_rows_[index].value->GetValue();
    }

    message += wxString::Format(wxT(" -%c%s"), option.short_name, argument);
  }

  return message;
}

void MessageBuilder::OnCommand(wxCommandEvent& /*event*/) { ShowOptionsOfSelectedCommand(); }

// Follows a ticked or unticked option. The row is taken from the event's id, which is what the
// contiguous ranges of the option widgets are for.
void MessageBuilder::OnOptionUsed(wxCommandEvent& event) {
  byte const index = static_cast<byte>(event.GetId() - kIdCheckboxOptionFirst);

  EnableOptionValue(index, option_rows_[index].use->IsChecked());
  UpdatePreview();
}

void MessageBuilder::OnOptionChanged(wxCommandEvent& /*event*/) { UpdatePreview(); }

/*
 * Hands the message to the input field, without sending it. Deliberately not sent: it can be
 * corrected or extended by hand there first, and Send stays the one place a message leaves for
 * the firmware. The window closes with it, since what there was to do here is done - hidden
 * rather than destroyed, so the next Create brings back the command that was selected.
 */
void MessageBuilder::OnInsert(wxCommandEvent& /*event*/) {
  SerialShim::GetInstance().SetInput(BuildMessage());
  Hide();
}

void MessageBuilder::OnClose(wxCloseEvent& /*event*/) {
  /*
   * Hide rather than destroy: GetInstance() keeps handing out this very dialog, so a
   * destroyed one would leave the singleton pointing at freed memory. The parent
   * window destroys it when the application exits.
   */
  Hide();
}
