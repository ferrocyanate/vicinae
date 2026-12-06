#pragma once
#include <QtQml/qqmlregistration.h>
#include <QVariantList>
#include <QVariantMap>
#include <functional>
#include <optional>
#include "ui/quick/completion-model.hpp"
#include "ui/views/bridge-view.hpp"

struct BrowserPromptConfig {
  QString submitLabel = QStringLiteral("Save");
  QString primaryLabel;
  QString primaryPlaceholder;
  QString primaryInitialValue;
  QString primaryInfo;
  bool hasSecondary = false;
  QString secondaryLabel;
  QString secondaryPlaceholder;
  QString secondaryInitialValue;
  bool hasDropdown = false;
  QString dropdownLabel;
  QVariantList dropdownItems;
  QString dropdownInitialId;
};

class BrowserPromptFormViewHost : public FormViewBase {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserPromptFormViewHost)
  QML_UNCREATABLE("")

signals:
  void formChanged();

public:
  using SubmitFn = std::function<std::optional<QString>(const QString &primary, const QString &secondary,
                                                        const QString &dropdownId)>;

  Q_PROPERTY(QString primaryLabel READ primaryLabel CONSTANT)
  Q_PROPERTY(QString primaryPlaceholder READ primaryPlaceholder CONSTANT)
  Q_PROPERTY(QString primaryInfo READ primaryInfo CONSTANT)
  Q_PROPERTY(QString primaryValue READ primaryValue WRITE setPrimaryValue NOTIFY formChanged)
  Q_PROPERTY(QString primaryError READ primaryError NOTIFY formChanged)

  Q_PROPERTY(bool hasSecondary READ hasSecondary CONSTANT)
  Q_PROPERTY(QString secondaryLabel READ secondaryLabel CONSTANT)
  Q_PROPERTY(QString secondaryPlaceholder READ secondaryPlaceholder CONSTANT)
  Q_PROPERTY(QString secondaryValue READ secondaryValue WRITE setSecondaryValue NOTIFY formChanged)
  Q_PROPERTY(QString secondaryError READ secondaryError NOTIFY formChanged)

  Q_PROPERTY(bool hasDropdown READ hasDropdown CONSTANT)
  Q_PROPERTY(QString dropdownLabel READ dropdownLabel CONSTANT)
  Q_PROPERTY(CompletionModel *dropdownModel READ dropdownModel CONSTANT)
  Q_PROPERTY(QVariantMap selectedDropdown READ selectedDropdown NOTIFY formChanged)

  BrowserPromptFormViewHost(BrowserPromptConfig config, SubmitFn onSubmit);

  QUrl qmlComponentUrl() const override;
  QVariantMap qmlProperties() override;
  void initialize() override;

  QString primaryLabel() const { return m_config.primaryLabel; }
  QString primaryPlaceholder() const { return m_config.primaryPlaceholder; }
  QString primaryInfo() const { return m_config.primaryInfo; }
  QString primaryValue() const { return m_primaryValue; }
  QString primaryError() const { return m_primaryError; }

  void setPrimaryValue(const QString &v) {
    if (m_primaryValue != v) {
      m_primaryValue = v;
      m_primaryError.clear();
      emit formChanged();
    }
  }

  bool hasSecondary() const { return m_config.hasSecondary; }
  QString secondaryLabel() const { return m_config.secondaryLabel; }
  QString secondaryPlaceholder() const { return m_config.secondaryPlaceholder; }
  QString secondaryValue() const { return m_secondaryValue; }
  QString secondaryError() const { return m_secondaryError; }

  void setSecondaryValue(const QString &v) {
    if (m_secondaryValue != v) {
      m_secondaryValue = v;
      m_secondaryError.clear();
      emit formChanged();
    }
  }

  bool hasDropdown() const { return m_config.hasDropdown; }
  QString dropdownLabel() const { return m_config.dropdownLabel; }
  CompletionModel *dropdownModel() { return &m_dropdownModel; }
  QVariantMap selectedDropdown() const { return m_selectedDropdown; }

  Q_INVOKABLE void selectDropdown(const QVariantMap &item);
  Q_INVOKABLE void submit();

private:
  BrowserPromptConfig m_config;
  SubmitFn m_onSubmit;
  CompletionModel m_dropdownModel{this};
  QString m_primaryValue;
  QString m_primaryError;
  QString m_secondaryValue;
  QString m_secondaryError;
  QVariantMap m_selectedDropdown;
};
