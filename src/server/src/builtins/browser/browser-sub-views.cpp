#include "builtins/browser/browser-sub-views.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "builtins/browser/lucky-resolver.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include <QKeyEvent>
#include <unordered_map>

using namespace vicinae::browser;
using namespace vicinae::browser_ui;

// --- BrowserGroupDetailViewHost ---

BrowserGroupDetailViewHost::BrowserGroupDetailViewHost(std::string browserId, int groupId)
    : m_browserId(std::move(browserId)), m_groupId(groupId) {}

QString BrowserGroupDetailViewHost::initialNavigationTitle() const { return tr("Tab Group"); }

ImageURL BrowserGroupDetailViewHost::initialNavigationIcon() const {
  return ImageURL(BuiltinIcon::Layers).setBackgroundTint(SemanticColor::Red);
}

void BrowserGroupDetailViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_tabsSection);

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::tabsChanged, this, &BrowserGroupDetailViewHost::reload);
  connect(browser, &BrowserExtensionService::tabGroupsChanged, this, &BrowserGroupDetailViewHost::reload);
  connect(browser, &BrowserExtensionService::mediaChanged, this, &BrowserGroupDetailViewHost::reload);
}

void BrowserGroupDetailViewHost::loadInitialData() {
  context()->services->browserExtension()->fetchMediaSessions();
  reload();
}

void BrowserGroupDetailViewHost::onReactivated() {
  ListViewHost::onReactivated();
  context()->services->browserExtension()->fetchMediaSessions();
  reload();
}

bool BrowserGroupDetailViewHost::inputFilter(QKeyEvent *event) {
  return handleSearchAndClearKeyPress(event, false, searchText(), tr("Filter cleared"), {}, [this]() {
    if (!searchText().isEmpty()) {
      clearSearchText();
      context()->services->toastService()->success(tr("Filter cleared"));
    }
  });
}

void BrowserGroupDetailViewHost::reload() {
  const auto *service = context()->services->browserExtension();
  const auto group = service->findTabGroup(m_browserId, m_groupId);

  const QString groupName = (group && group->title && !group->title->empty())
                                ? QString::fromStdString(*group->title)
                                : tr("Tab Group #%1").arg(m_groupId);
  setNavigationTitle(groupName);
  setSearchPlaceholderText(tr("Filter tabs in \"%1\"...").arg(groupName));

  std::unordered_map<int, BrowserExtensionService::BrowserMediaItem> mediaByTab;
  for (const auto &m : service->mediaSessions()) {
    if (m.browserId == m_browserId) mediaByTab.emplace(m.tabId, m);
  }
  std::unordered_map<int, BrowserExtensionService::BrowserWindow> winById;
  for (const auto &w : service->windows()) {
    if (w.browserId == m_browserId) winById.emplace(w.id, w);
  }

  std::optional<int> currentTabId;
  double bestActiveScore = -1.0;
  for (const auto &tab : service->tabs()) {
    if (tab.browserId != m_browserId || tab.groupId.value_or(-1) != m_groupId || !tab.active) continue;
    bool isWinFocused = false;
    if (auto wIt = winById.find(tab.windowId); wIt != winById.end()) { isWinFocused = wIt->second.focused; }
    const double score = (isWinFocused ? 1e18 : 0.0) + tab.lastAccessed;
    if (score > bestActiveScore) {
      bestActiveScore = score;
      currentTabId = tab.id;
    }
  }

  std::vector<BrowserTabEntry> entries;
  for (auto &tab : service->tabs()) {
    if (tab.browserId != m_browserId || tab.groupId.value_or(-1) != m_groupId) continue;
    BrowserTabEntry entry;
    entry.frecency = service->frecencyBoost(tab.url);
    entry.group = group;
    entry.isCurrentTab = (currentTabId && tab.id == *currentTabId);
    if (auto mIt = mediaByTab.find(tab.id); mIt != mediaByTab.end()) entry.media = mIt->second;
    if (auto wIt = winById.find(tab.windowId); wIt != winById.end()) entry.window = wIt->second;
    entry.tab = std::move(tab);
    entries.emplace_back(std::move(entry));
  }

  if (entries.empty() && !m_popping) {
    m_popping = true;
    context()->navigation->popCurrentView();
    return;
  }

  m_tabsSection.setItems(std::move(entries));
}

std::unique_ptr<ActionPanelState> BrowserGroupDetailViewHost::emptyActionPanel() {
  auto panel = std::make_unique<ListActionPanelState>();
  if (const auto group = context()->services->browserExtension()->findTabGroup(m_browserId, m_groupId)) {
    auto *sec = panel->createSection();
    auto *editGroup =
        new StaticAction(tr("Edit Group..."), BuiltinIcon::Pencil, [g = *group](ApplicationContext *c) {
          BrowserPromptConfig cfg{
              .submitLabel = tr("Save Group"),
              .primaryLabel = tr("Group Name"),
              .primaryInitialValue = QString::fromStdString(g.title.value_or("")),
              .hasDropdown = true,
              .dropdownLabel = tr("Color"),
              .dropdownItems = vicinae::browser_ui::tabGroupColorItems(),
              .dropdownInitialId = QString::fromStdString(g.color),
          };
          auto *form = new BrowserPromptFormViewHost(
              std::move(cfg),
              [g, c](const QString &name, const QString &, const QString &color) -> std::optional<QString> {
                const auto toast = c->services->toastService();
                c->services->browserExtension()
                    ->updateTabGroup(g.browserId, g.id, name.trimmed().toStdString(), color.toStdString(),
                                     std::nullopt)
                    .then(toast, [toast](const std::expected<void, std::string> &res) {
                      if (!res)
                        toast->failure(QString::fromStdString(res.error()));
                      else
                        toast->success(tr("Tab group updated"));
                    });
                return std::nullopt;
              });
          c->navigation->pushView(form);
        });
    BrowserShortcutsRegistry::instance()->apply(editGroup, BrowserShortcutId::GroupEdit);
    sec->addAction(editGroup);
  }
  return panel;
}

// --- BrowserTabSearchViewHost ---

BrowserTabSearchViewHost::BrowserTabSearchViewHost(BrowserExtensionService::BrowserTab tab)
    : m_tab(std::move(tab)) {}

QString BrowserTabSearchViewHost::initialNavigationTitle() const {
  return tr("Search in: %1").arg(QString::fromStdString(m_tab.effectiveTitle()));
}

ImageURL BrowserTabSearchViewHost::initialNavigationIcon() const { return m_tab.icon(); }

QUrl BrowserTabSearchViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserTabSearchView"); }

QVariantMap BrowserTabSearchViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserTabSearchViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_webSection);
  m_webSection.setSpecificTargetTab(m_tab);
  m_webSection.setOnFillQuery([this](const QString &q) { setSearchText(q); });

  setSearchPlaceholderText(tr("Search Google, enter URL, or leading space for Lucky..."));

  connect(&m_suggestClient, &WebSuggestClient::suggestionsReady, this,
          [this](const QString &q, const std::vector<WebSuggestion> &suggestions) {
            if (q == m_currentQuery.trimmed()) { refreshResults(suggestions); }
          });
}

void BrowserTabSearchViewHost::loadInitialData() {
  prewarmGoogleLucky(context()->services->browserExtension());
  refreshResults({});
}

void BrowserTabSearchViewHost::onDeactivate() { cancelGoogleLuckyPrefetch(); }

void BrowserTabSearchViewHost::beforePop() {
  ListViewHost::beforePop();
  cancelGoogleLuckyPrefetch();
}

bool BrowserTabSearchViewHost::isLuckyOnboarding() const {
  return !m_currentQuery.isEmpty() && m_currentQuery.trimmed().isEmpty();
}

void BrowserTabSearchViewHost::textChanged(const QString &text) {
  const bool wasLuckyLeading = m_currentQuery.startsWith(u' ');
  m_currentQuery = text;
  const bool nextLucky = isLuckyOnboarding();
  const bool nextLuckyLeading = text.startsWith(u' ');
  if (nextLucky != m_isLuckyOnboarding) {
    m_isLuckyOnboarding = nextLucky;
    emit emptyStateChanged();
  }
  if (nextLuckyLeading && !wasLuckyLeading) {
    if (auto *nav = context() ? context()->navigation.get() : nullptr) {
      nav->requestVisualEffect(QStringLiteral("lucky"), browserIconImage(BrowserIconId::LuckySearch, true));
    }
  }

  updateGoogleLuckyQueryPrefetch(context()->services->browserExtension(), m_tab.browserId, text);
  refreshResults({});
  m_suggestClient.requestSuggestions(text);
}

bool BrowserTabSearchViewHost::inputFilter(QKeyEvent *event) {
  return handleSearchAndClearKeyPress(event, false, m_currentQuery, tr("Search cleared"), {}, [this]() {
    if (!m_currentQuery.isEmpty()) {
      clearSearchText();
      context()->services->toastService()->success(tr("Search cleared"));
    }
  });
}

void BrowserTabSearchViewHost::refreshResults(const std::vector<WebSuggestion> &suggestions) {
  m_webSection.setQueryAndSuggestions(m_currentQuery, suggestions);
}

QString BrowserTabSearchViewHost::emptyTitle() const {
  if (m_isLuckyOnboarding) return tr("I'm Feeling Lucky");
  return tr("Search in %1").arg(m_tab.host());
}

QString BrowserTabSearchViewHost::emptyDescription() const {
  if (m_isLuckyOnboarding) {
    return tr("Type to navigate this tab straight to the top Google result.");
  }
  return tr("Type a query or URL to navigate \"%1\". Leading space triggers Lucky Search.")
      .arg(QString::fromStdString(m_tab.effectiveTitle()));
}

ImageUrl BrowserTabSearchViewHost::emptyIcon() const {
  return ImageUrl(
      browserIconImage(m_isLuckyOnboarding ? BrowserIconId::LuckySearch : BrowserIconId::WebSearch, true));
}

std::unique_ptr<ActionPanelState> BrowserTabSearchViewHost::emptyActionPanel() {
  auto panel = std::make_unique<ListActionPanelState>();
  if (!m_currentQuery.isEmpty()) {
    auto *sec = panel->createSection();
    auto *clearAct = new StaticAction(tr("Clear Search"), BuiltinIcon::Xmark,
                                      [this](ApplicationContext *) { clearSearchText(); });
    BrowserShortcutsRegistry::instance()->apply(clearAct, BrowserShortcutId::HubClearSearch);
    sec->addAction(clearAct);
  }
  return panel;
}

// --- BrowserPageInputSection & BrowserPageInputSearchViewHost ---

void BrowserPageInputSection::setState(const BrowserExtensionService::BrowserTab &tab, const QString &inputId,
                                       const QString &inputLabel, const QString &query,
                                       const std::vector<WebSuggestion> &suggestions) {
  m_tab = tab;
  m_inputId = inputId;
  m_inputLabel = inputLabel;
  m_rows.clear();

  if (m_inputId.isEmpty()) {
    notifyItemsRefreshed();
    return;
  }

  const QString trimmed = query.trimmed();
  const QString targetLabel = m_inputLabel.isEmpty() ? tr("Page Input") : m_inputLabel;

  if (trimmed.isEmpty()) {
    m_rows.push_back({
        .id = QStringLiteral("focus:%1").arg(m_inputId),
        .title = tr("Focus \"%1\"").arg(targetLabel),
        .subtitle = tr("Switch to tab and focus input box"),
        .queryText = {},
        .focusOnly = true,
        .icon = browserIconImage(BrowserIconId::PageInputFocus, true),
    });
    notifyItemsRefreshed();
    return;
  }

  m_rows.push_back({
      .id = QStringLiteral("submit:%1").arg(trimmed),
      .title = tr("Submit \"%1\"").arg(trimmed),
      .subtitle = tr("Search inside \"%1\" on %2").arg(targetLabel, m_tab.host()),
      .queryText = trimmed,
      .focusOnly = false,
      .icon = browserIconImage(BrowserIconId::PageInputSubmit, true),
  });

  for (const auto &s : suggestions) {
    const QString st = s.text.trimmed();
    if (st.isEmpty() || st.compare(trimmed, Qt::CaseInsensitive) == 0) continue;
    m_rows.push_back({
        .id = QStringLiteral("sug:%1").arg(st),
        .title = st,
        .subtitle = {},
        .queryText = st,
        .focusOnly = false,
        .icon = browserIconImage(BrowserIconId::PageInputSuggestion, true),
    });
  }

  notifyItemsRefreshed();
}

QString BrowserPageInputSection::sectionName() const { return tr("Target Page Input ({count})"); }

std::unique_ptr<ActionPanelState> BrowserPageInputSection::actionPanel(int i) const {
  const auto &row = m_rows[i];
  auto panel = std::make_unique<ListActionPanelState>();
  auto *sec = panel->createSection();

  const auto runSearch = [tab = m_tab, inputId = m_inputId, q = row.queryText,
                          focusOnly = row.focusOnly](ApplicationContext *c, bool submit) {
    const auto toast = c->services->toastService();
    c->services->browserExtension()
        ->executePageSearch(tab, inputId.toStdString(), q.toStdString(), submit)
        .then(toast, [toast, submit, focusOnly](const std::expected<void, std::string> &res) {
          if (!res)
            toast->failure(QString::fromStdString(res.error()));
          else if (focusOnly)
            toast->success(tr("Focused input field"));
          else
            toast->success(submit ? tr("Search submitted") : tr("Input filled"));
        });
    c->navigation->closeWindow({.clearRootSearch = true});
  };

  const auto *reg = BrowserShortcutsRegistry::instance();
  using SId = BrowserShortcutId;

  if (row.focusOnly) {
    auto *focusAct = new StaticAction(tr("Focus Input Field"), BuiltinIcon::ArrowRight,
                                      [runSearch](ApplicationContext *c) { runSearch(c, false); });
    reg->apply(focusAct, SId::PageInputFocus);
    sec->addAction(focusAct);
    return panel;
  }

  auto *submitAct = new StaticAction(tr("Fill & Submit Search"), BuiltinIcon::MagnifyingGlass,
                                     [runSearch](ApplicationContext *c) { runSearch(c, true); });
  reg->apply(submitAct, SId::PageInputSubmit);
  sec->addAction(submitAct);

  auto *fillOnly = new StaticAction(tr("Fill Without Submitting"), BuiltinIcon::Pencil,
                                    [runSearch](ApplicationContext *c) { runSearch(c, false); });
  reg->apply(fillOnly, SId::PageInputFill);
  sec->addAction(fillOnly);

  if (m_onFillQuery && !row.queryText.isEmpty()) {
    auto *useQuery = new StaticAction(
        tr("Use as Query"), BuiltinIcon::ArrowLeft,
        [fn = m_onFillQuery, q = row.queryText](ApplicationContext *) { fn(q + QStringLiteral(" ")); });
    reg->apply(useQuery, SId::PageInputUseQuery);
    sec->addAction(useQuery);
  }

  return panel;
}

BrowserPageInputSearchViewHost::BrowserPageInputSearchViewHost(BrowserExtensionService::BrowserTab tab)
    : m_tab(std::move(tab)) {}

QString BrowserPageInputSearchViewHost::initialNavigationTitle() const {
  return tr("Input Search: %1").arg(QString::fromStdString(m_tab.effectiveTitle()));
}

ImageURL BrowserPageInputSearchViewHost::initialNavigationIcon() const { return m_tab.icon(); }

QUrl BrowserPageInputSearchViewHost::qmlComponentUrl() const {
  return qml::componentUrl(u"BrowserPageInputSearchView");
}

QUrl BrowserPageInputSearchViewHost::qmlSearchAccessoryUrl() const {
  return qml::componentUrl(u"PageInputFilterAccessory");
}

QVariantMap BrowserPageInputSearchViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserPageInputSearchViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_section);
  m_section.setOnFillQuery([this](const QString &q) { setSearchText(q); });

  const QString urlLower = QString::fromStdString(m_tab.url).toLower();
  m_suggestClient.setYoutubeMode(urlLower.contains(u"youtube.com") || urlLower.contains(u"youtu.be"));
  m_suggestClient.setFilterPrefixes(false);

  setSearchPlaceholderText(tr("Type text to fill into page input..."));

  connect(&m_suggestClient, &WebSuggestClient::suggestionsReady, this,
          [this](const QString &q, const std::vector<WebSuggestion> &suggestions) {
            if (q == m_query.trimmed()) { rebuildSection(suggestions); }
          });
}

void BrowserPageInputSearchViewHost::loadInitialData() {
  m_scanning = true;
  m_scanError.clear();
  m_needsHostPermission = false;
  setLoading(true);
  emit inputStateChanged();

  auto *service = context()->services->browserExtension();
  service->scanPageInputs(m_tab).then(
      this, [this](const ipc_gen::Result<std::vector<ipc_gen::BrowserPageInputInfo>>::Type &res) {
        m_scanning = false;
        setLoading(false);

        if (!res) {
          m_scanError = QString::fromStdString(res.error());
          m_needsHostPermission = m_scanError.contains(u"<all_urls>");
          m_inputs.clear();
          m_inputFilterModel.setItems({});
          m_currentInputId.clear();
          m_currentInputLabel.clear();
          emit inputStateChanged();
          rebuildSection({});
          setActions(emptyActionPanel());
          return;
        }

        m_inputs = *res;
        QVariantList items;
        items.reserve(m_inputs.size());
        for (const auto &in : m_inputs) {
          items.push_back(QVariantMap{
              {QStringLiteral("id"), QString::fromStdString(in.id)},
              {QStringLiteral("displayName"), QString::fromStdString(in.label)},
          });
        }
        m_inputFilterModel.setItems(items);

        if (!m_inputs.empty()) {
          m_currentInputId = QString::fromStdString(m_inputs.front().id);
          m_currentInputLabel = QString::fromStdString(m_inputs.front().label);
          if (m_query.isEmpty() && !m_inputs.front().value.empty()) {
            setSearchText(QString::fromStdString(m_inputs.front().value));
          }
        } else {
          m_currentInputId.clear();
          m_currentInputLabel.clear();
          setActions(emptyActionPanel());
        }

        emit inputStateChanged();
        rebuildSection({});
        m_suggestClient.requestSuggestions(m_query);
      });
}

void BrowserPageInputSearchViewHost::textChanged(const QString &text) {
  m_query = text;
  rebuildSection({});
  m_suggestClient.requestSuggestions(text);
}

bool BrowserPageInputSearchViewHost::inputFilter(QKeyEvent *event) {
  return handleSearchAndClearKeyPress(event, false, m_query, tr("Cleared"), {}, [this]() {
    if (!m_query.isEmpty()) clearSearchText();
  });
}

void BrowserPageInputSearchViewHost::setInputFilter(const QString &id) {
  for (const auto &in : m_inputs) {
    if (QString::fromStdString(in.id) == id) {
      m_currentInputId = id;
      m_currentInputLabel = QString::fromStdString(in.label);
      emit inputStateChanged();
      rebuildSection({});
      return;
    }
  }
}

void BrowserPageInputSearchViewHost::rebuildSection(const std::vector<WebSuggestion> &suggestions) {
  m_section.setState(m_tab, m_currentInputId, m_currentInputLabel, m_query, suggestions);
}

QString BrowserPageInputSearchViewHost::emptyTitle() const {
  if (m_scanning) return tr("Scanning page inputs...");
  if (!m_scanError.isEmpty()) return tr("Cannot scan page inputs");
  return tr("No visible input box found");
}

QString BrowserPageInputSearchViewHost::emptyDescription() const {
  if (m_scanning) return tr("Inspecting \"%1\"...").arg(QString::fromStdString(m_tab.effectiveTitle()));
  if (!m_scanError.isEmpty()) return m_scanError;
  return tr("No focusable search or text input was detected on %1.").arg(m_tab.host());
}

ImageUrl BrowserPageInputSearchViewHost::emptyIcon() const {
  if (m_needsHostPermission || !m_scanError.isEmpty()) {
    return ImageUrl(ImageURL::builtin(BuiltinIcon::Warning).setFill(SemanticColor::Red));
  }
  return ImageUrl(ImageURL::builtin(BuiltinIcon::MagnifyingGlass));
}

std::unique_ptr<ActionPanelState> BrowserPageInputSearchViewHost::emptyActionPanel() {
  auto panel = std::make_unique<ListActionPanelState>();
  auto *sec = panel->createSection();

  if (m_needsHostPermission) {
    auto *reqPerm =
        new StaticAction(tr("Grant Page Access Permission"), BuiltinIcon::Shield01,
                         [bId = m_tab.browserId](ApplicationContext *c) {
                           const auto toast = c->services->toastService();
                           c->services->browserExtension()
                               ->requestPermission(bId, BrowserExtensionService::ALL_URLS_PERMISSION)
                               .then(toast, [toast](const std::expected<void, std::string> &res) {
                                 if (!res) toast->failure(QString::fromStdString(res.error()));
                               });
                           c->navigation->closeWindow({.clearRootSearch = true});
                         });
    reqPerm->setShortcut(Keyboard::Shortcut::enter());
    sec->addAction(reqPerm);
  }

  auto *rescan = new StaticAction(tr("Rescan Page Inputs"), BuiltinIcon::ArrowClockwise,
                                  [this](ApplicationContext *) { loadInitialData(); });
  BrowserShortcutsRegistry::instance()->apply(rescan, BrowserShortcutId::PageInputRescan);
  sec->addAction(rescan);

  return panel;
}
