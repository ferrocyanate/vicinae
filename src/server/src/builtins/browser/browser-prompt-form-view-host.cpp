#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "navigation-controller.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"

BrowserPromptFormViewHost::BrowserPromptFormViewHost(BrowserPromptConfig config, SubmitFn onSubmit)
    : FormViewBase(), m_config(std::move(config)), m_onSubmit(std::move(onSubmit)),
      m_primaryValue(m_config.primaryInitialValue), m_secondaryValue(m_config.secondaryInitialValue) {}

QUrl BrowserPromptFormViewHost::qmlComponentUrl() const {
  return qml::componentUrl(u"BrowserPromptFormView");
}

QVariantMap BrowserPromptFormViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserPromptFormViewHost::initialize() {
  BaseView::initialize();

  if (m_config.hasDropdown && !m_config.dropdownItems.isEmpty()) {
    m_dropdownModel.setItems(m_config.dropdownItems);
    m_selectedDropdown = m_config.dropdownItems.first().toMap();
    for (const auto &v : m_config.dropdownItems) {
      const auto map = v.toMap();
      if (map.value(QStringLiteral("id")).toString() == m_config.dropdownInitialId) {
        m_selectedDropdown = map;
        break;
      }
    }
  }

  auto panel = std::make_unique<FormActionPanelState>();
  auto section = panel->createSection();
  auto submitAction = new StaticAction(m_config.submitLabel, ImageURL::builtin(BuiltinIcon::EnterKey),
                                       [this]() { submit(); });
  submitAction->setShortcut(Keyboard::Shortcut::enter());
  section->addAction(submitAction);
  setActions(std::move(panel));

  emit formChanged();
}

void BrowserPromptFormViewHost::selectDropdown(const QVariantMap &item) {
  m_selectedDropdown = item;
  emit formChanged();
}

void BrowserPromptFormViewHost::submit() {
  m_primaryError.clear();
  m_secondaryError.clear();

  const QString dropdownId = m_selectedDropdown.value(QStringLiteral("id")).toString();
  if (m_onSubmit) {
    if (const auto err = m_onSubmit(m_primaryValue, m_secondaryValue, dropdownId)) {
      m_primaryError = *err;
      emit formChanged();
      return;
    }
  }

  popSelf();
}
