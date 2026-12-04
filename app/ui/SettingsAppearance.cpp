#include "ui/SettingsInternal.h"

namespace cr::settings_detail {

void SettingsPage::buildAppearance() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 16;
  card->cross = Align::Stretch;
  card->add(SectionHead(L"\xE713", L"Appearance"));
  const vw::Settings& st = Ctl().user.settings;
  m_editMode = Pal().dark ? 1 : 0;

  card->add(DimLabel(L"Theme"));
  m_theme = std::make_shared<Pills>(std::vector<std::wstring>{L"System", L"Light", L"Dark"},
                                    [this](int i) {
                                      Ctl().user.settings.appearance = i;
                                      Ctl().user.markDirty();
                                      H()->applyTheme();
                                      m_editMode = Pal().dark ? 1 : 0;
                                      loadEditedColour();
                                      highlight();
                                    });
  card->add(m_theme);

  m_oled = SwitchRow(L"OLED black", L"Pure black backgrounds, to save power on OLED screens.",
                     st.oled, [](bool on) {
                       Ctl().user.settings.oled = on;
                       Ctl().user.markDirty();
                       H()->applyTheme();
                     });
  card->add(m_oled);

  auto const head = std::make_shared<Stack>(false);
  head->cross = Align::Center;
  auto const lbl = DimLabel(L"Colour theme");
  lbl->flex = 1;
  head->add(lbl);
  m_modeTabs = std::make_shared<Pills>(std::vector<std::wstring>{L"Light", L"Dark"}, [this](int m) {
    m_editMode = m;
    loadEditedColour();
    highlight();
  });
  head->add(m_modeTabs);
  card->add(head);
  m_hint = DimLabel(L"", 12.5f, 400);
  card->add(m_hint);
  m_kinds = std::make_shared<Pills>(std::vector<std::wstring>{L"Default", L"Neon Pink", L"Custom"},
                                    [this](int k) {
                                      Ctl().user.settings.colorKind[m_editMode] = k;
                                      Ctl().user.markDirty();
                                      if (m_editMode == (Pal().dark ? 1 : 0)) H()->applyTheme();
                                      highlight();
                                    });
  card->add(m_kinds);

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
  m_hex->a11y.name = L"Colour as hex";
  m_hex->width = 120;
  m_hex->onChange = [this](const std::wstring& t0) {
    if (m_syncing) return;
    std::wstring t = t0;
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    if (t.size() != 6) return;
    wchar_t* end = nullptr;
    unsigned long const rgb = wcstoul(t.c_str(), &end, 16);
    if (!end || *end) return;
    ToHsv(Rgb(static_cast<uint32_t>(rgb)), m_h, m_s, m_v);
    m_picker->set(m_h, m_s, m_v);
    applyCustom(true, false);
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
    d->a11y.name = L"Preset colour";
    presets->add(d);
  }
  pick->add(presets);
  auto const reset = std::make_shared<Button>(L"Reset", [this] { resetColour(); }, false);
  pick->add(reset);
  m_custom->add(pick);
  card->add(m_custom);

  card->add(SwitchRow(L"Album art colours", L"Now Playing takes its accent from the song's cover.",
                      st.artColors, [](bool on) {
                        Ctl().user.settings.artColors = on;
                        Ctl().user.markDirty();
                      }));
  card->add(SwitchRow(L"Album art colours on the player bar",
                      L"The bar's buttons and sliders take the cover's colour too.",
                      st.barArtColors, [](bool on) {
                        Ctl().user.settings.barArtColors = on;
                        Ctl().user.markDirty();
                      }));
  card->add(SwitchRow(L"Skip intro animation", L"Go straight to your library when the app starts.",
                      st.skipSplash, [](bool on) {
                        Ctl().user.settings.skipSplash = on;
                        Ctl().user.markDirty();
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
  m_theme->select(st.appearance);
  m_modeTabs->select(m_editMode);
  m_kinds->select(st.colorKind[m_editMode]);
  bool const dark = Pal().dark;
  bool const custom = st.colorKind[m_editMode] == 2;
  if (m_oled->visible != dark || m_custom->visible != custom) {
    m_oled->visible = dark;
    m_custom->visible = custom;
    invalidateLayout();
  }
  bool const now = m_editMode == (dark ? 1 : 0);
  const wchar_t* hint = nullptr;
  if (now)
    hint = m_editMode != 0 ? L"Used while the app is dark." : L"Used while the app is light.";
  else
    hint = m_editMode != 0 ? L"Used when the app is dark. You are in light mode right now."
                           : L"Used when the app is light. You are in dark mode right now.";
  m_hint->setText(hint);
  invalidate();
}

}  // namespace cr::settings_detail
