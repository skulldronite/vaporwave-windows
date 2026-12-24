// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SettingsInternal.h"
#include "util/I18n.h"

#include <algorithm>
#include <cwctype>

namespace cr::settings_detail {

void SettingsPage::buildAppearance() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 16;
  card->cross = Align::Stretch;
  card->add(SectionHead(L"\xE713", Tr(L"Appearance")));
  const vw::Settings& st = Ctl().user.settings;
  m_editMode = Pal().dark ? 1 : 0;

  // the theme: three little pictures of the app. The accent colour below belongs to whichever of
  // Light and Dark is showing, so choosing a tile is also choosing which colour you are editing.
  card->add(DimLabel(Tr(L"Theme")));
  auto const tiles = std::make_shared<PresetRow>();
  tiles->rowHeight = ThemeTile::kHeight;
  tiles->gap = 12;
  const std::pair<const wchar_t*, ThemeTile::Look> looks[] = {
      {TrP(L"System"), ThemeTile::Look::System},
      {TrP(L"Light"), ThemeTile::Look::Light},
      {TrP(L"Dark"), ThemeTile::Look::Dark}};
  for (int i = 0; i < 3; ++i) {
    m_themeTiles[static_cast<size_t>(i)] =
        std::make_shared<ThemeTile>(looks[i].first, looks[i].second, [this, i] {
          Ctl().user.settings.appearance = i;
          Ctl().user.markDirty();
          H()->applyTheme();
          m_editMode = Pal().dark ? 1 : 0;
          loadEditedColour();
          highlight();
        });
    tiles->add(m_themeTiles[static_cast<size_t>(i)]);
  }
  card->add(tiles);

  // the accent colour of the theme that is showing
  auto const head = std::make_shared<Stack>(false);
  head->cross = Align::Center;
  auto const lbl = DimLabel(Tr(L"Accent Colour"));
  head->add(lbl);
  card->add(head);
  auto const chips = std::make_shared<PresetRow>();
  chips->rowHeight = 44;
  chips->gap = 10;
  const wchar_t* const kindNames[] = {TrP(L"Default"), L"Vaporwave", TrP(L"Custom")};
  for (int k = 0; k < 3; ++k) {
    auto const chip = std::make_shared<PresetButton>(kindNames[k], [this, k] {
      Ctl().user.settings.colorKind[m_editMode] = k;
      Ctl().user.markDirty();
      H()->applyTheme();
      highlight();
    });
    chip->a11y.name = Fmt(L"{} accent colour", kindNames[k]);
    m_kindChips[static_cast<size_t>(k)] = chip;
    chips->add(chip);
  }
  card->add(chips);

  // the custom colour
  m_custom = std::make_shared<Stack>(true);
  m_custom->spacing = 12;
  m_custom->cross = Align::Stretch;
  m_picker = std::make_shared<ColorPicker>();
  m_picker->onChange = [this](float h, float s, float v, bool final) {
    m_h = h;
    m_s = s;
    m_v = v;
    applyCustom(final, true);
  };
  m_custom->add(m_picker);
  auto const pick = std::make_shared<WrapRow>();
  pick->hGap = 12;
  pick->vGap = 8;
  m_swatch =
      std::make_shared<ColorDot>(Color{.r = 0.3f, .g = 0.5f, .b = 0.85f, .a = 1}, 40.0f, nullptr);
  pick->add(m_swatch);
  m_hex = std::make_shared<TextInput>(L"#RRGGBB");
  m_hex->searchIcon = false;
  m_hex->a11y.name = Tr(L"Colour as hex");
  m_hex->width = 120;
  m_hex->onChange = [this](const std::wstring& t0) {
    if (m_syncing) return;
    std::wstring t = t0;
    while (!t.empty() && std::iswspace(t.back()))
      t.pop_back();
    size_t const first = t.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) return;
    t.erase(0, first);
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    if (t.size() != 6) return;
    // only hex digits: wcstoul would also take a sign, spaces or a "0x" prefix
    if (!std::ranges::all_of(t, [](wchar_t ch) { return ch < 128 && std::iswxdigit(ch) != 0; }))
      return;
    unsigned long const rgb = wcstoul(t.c_str(), nullptr, 16);
    ToHsv(Rgb(static_cast<uint32_t>(rgb)), m_h, m_s, m_v);
    m_picker->set(m_h, m_s, m_v);
    applyCustom(false, true);  // keep what the user typed; save the colour and apply the theme
  };
  pick->add(m_hex);
  auto const presets = std::make_shared<Stack>(false);
  presets->spacing = 8;
  presets->cross = Align::Center;
  presets->height = 40;
  const uint32_t pre[] = {0xFF71CE, 0x01CDFE, 0x05FFA1, 0xB967FF,
                          0xFF9F43, 0xFF4D6D, 0xFFE66D, 0x4D7CFF};
  for (uint32_t const rgb : pre) {
    auto const d = std::make_shared<ColorDot>(Rgb(rgb), 28.0f, [this, rgb] {
      ToHsv(Rgb(rgb), m_h, m_s, m_v);
      m_picker->set(m_h, m_s, m_v);
      applyCustom(true, true);
    });
    d->a11y.name = Tr(L"Preset colour");
    presets->add(d);
  }
  pick->add(presets);
  auto const reset = std::make_shared<Button>(Tr(L"Reset"), [this] { resetColour(); }, false);
  pick->add(reset);
  m_custom->add(pick);
  m_customReveal = std::make_shared<Reveal>(m_custom);  // opens with an animation
  card->add(m_customReveal);

  card->add(SwitchRow(Tr(L"Album Art Colours"),
                      Tr(L"Now Playing takes its accent from the song's cover."), st.artColors,
                      [](bool on) {
                        Ctl().user.settings.artColors = on;
                        Ctl().user.markDirty();
                      }));
  card->add(SwitchRow(Tr(L"Album Art Colours on the Player Bar"),
                      Tr(L"The bar's buttons and sliders take the cover's colour too."),
                      st.barArtColors, [](bool on) {
                        Ctl().user.settings.barArtColors = on;
                        Ctl().user.markDirty();
                      }));
  card->add(SwitchRow(Tr(L"Skip Intro"), Tr(L"Go straight to your library when the app starts."),
                      st.skipSplash, [](bool on) {
                        Ctl().user.settings.skipSplash = on;
                        Ctl().user.markDirty();
                      }));
  card->add(SwitchRow(Tr(L"Enable Visualizer Tuning"),
                      Tr(L"Adds controls in FX Studio for how the bars react."),
                      st.visualizer.enabled, [](bool on) {
                        Ctl().user.settings.visualizer.enabled = on;
                        Ctl().user.markDirty();
                        Widget::invalidateLayout();
                      }));
  card->add(SwitchRow(
      Tr(L"Visualizer Gradients"),
      Tr(L"Blend colours across the visualizer. Turn off to use shades of your accent colour."),
      st.visualizerGradients, [](bool on) {
        Ctl().user.settings.visualizerGradients = on;
        Ctl().user.markDirty();
        Widget::invalidate();
      }));
  fold->addSection(card, false, 0);
  loadEditedColour();
}

void SettingsPage::loadEditedColour() {
  const vw::Settings& st = Ctl().user.settings;
  Color const seed{.r = st.customRgb[m_editMode][0],
                   .g = st.customRgb[m_editMode][1],
                   .b = st.customRgb[m_editMode][2],
                   .a = 1};
  ToHsv(seed, m_h, m_s, m_v);
  m_picker->set(m_h, m_s, m_v);
  applyCustom(true, false, false);
}

void SettingsPage::applyCustom(bool writeHex, bool store, bool markKind) {
  Color const c = FromHsv(m_h, m_s, m_v);
  m_swatch->setColor(c);
  if (writeHex) {
    const auto b = std::format(L"#{:02X}{:02X}{:02X}", std::lround(c.r * 255),
                               std::lround(c.g * 255), std::lround(c.b * 255));
    m_syncing = true;
    m_hex->setText(b);
    m_syncing = false;
  }
  if (!store) return;
  vw::Settings& st = Ctl().user.settings;
  st.customRgb[m_editMode][0] = c.r;
  st.customRgb[m_editMode][1] = c.g;
  st.customRgb[m_editMode][2] = c.b;
  if (markKind) st.colorKind[m_editMode] = 2;
  Ctl().user.markDirty();
  if (m_editMode == (Pal().dark ? 1 : 0)) H()->applyTheme();
  highlight();
}

void SettingsPage::resetColour() {
  vw::Settings& st = Ctl().user.settings;
  st.colorKind[m_editMode] = 0;
  st.customRgb[m_editMode][0] = 0.298f;
  st.customRgb[m_editMode][1] = 0.490f;
  st.customRgb[m_editMode][2] = 0.851f;
  Ctl().user.markDirty();
  loadEditedColour();
  if (m_editMode == (Pal().dark ? 1 : 0)) H()->applyTheme();
  highlight();
}

void SettingsPage::highlight() {
  const vw::Settings& st = Ctl().user.settings;
  auto const custom = [&](int mode) {
    return Color{
        .r = st.customRgb[mode][0], .g = st.customRgb[mode][1], .b = st.customRgb[mode][2], .a = 1};
  };
  // the tiles show the two themes the way they are set up now
  auto const kind = [&](int mode) { return static_cast<ColorKind>(st.colorKind[mode]); };
  Palette const light = BuildPalette(false, kind(0), custom(0));
  Palette const dark = BuildPalette(true, kind(1), custom(1));
  for (int i = 0; i < 3; ++i) {
    m_themeTiles[static_cast<size_t>(i)]->setChosen(st.appearance == i);
    m_themeTiles[static_cast<size_t>(i)]->setPalettes(light, dark);
  }
  // the accent choices, each with its own colour for the theme being edited
  bool const editDark = m_editMode == 1;
  m_kindChips[0]->setDot(BuildPalette(editDark, ColorKind::Default, Color{}).primary);
  m_kindChips[1]->setDot(BuildPalette(editDark, ColorKind::NeonPink, Color{}).primary);
  m_kindChips[2]->setDot(custom(m_editMode));
  for (int k = 0; k < 3; ++k)
    m_kindChips[static_cast<size_t>(k)]->setActive(st.colorKind[m_editMode] == k);
  bool const isCustom = st.colorKind[m_editMode] == 2;
  showCustom(isCustom);
  invalidate();
}

// the colour picker opens and closes with an animation; when the user opens it, the page follows
// its growth so the picker is in view without scrolling by hand
void SettingsPage::showCustom(bool on) {
  bool const first = !m_customShown;
  m_customShown = true;
  if (!first && m_customReveal->isOpen() == on) return;
  m_customReveal->setOpen(on, !first);
  if (on && !first) m_followReveal = true;
}

void SettingsPage::followReveal() {
  float const viewH = scroll->bounds().h;
  float const top = m_customReveal->toWindow(Point{}).y - scroll->toWindow(Point{}).y;
  float const bottom = top + m_customReveal->shownHeight() + 24;  // a little air under it
  if (bottom > viewH) scroll->scrollTo(scroll->offset() + bottom - viewH, false);
}

}  // namespace cr::settings_detail
