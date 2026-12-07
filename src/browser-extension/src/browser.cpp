#include <cstdint>
#include <cstdio>
#include <cstring>
#include <expected>
#include <functional>
#include <string>
#include <iostream>
#include <print>
#include <thread>
#include <unordered_map>
#include <QCoreApplication>
#include <QLocalSocket>
#include <glaze/glaze.hpp>
#include "common/common.hpp"
#include "common/frame-parser.hpp"
#include "generated/browser-ipc-client.hpp"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

static constexpr int CONNECT_TIMEOUT_MS = 3000;
static constexpr uint32_t MAX_MESSAGE_SIZE = 64 * 1024 * 1024;

static void sendToExtension(std::string_view message) {
  uint32_t size = message.size();
  std::cout.write(reinterpret_cast<const char *>(&size), sizeof(size));
  std::cout.write(message.data(), message.size());
  std::cout.flush();
}

class LocalSocketTransport : public ipc::AbstractTransport {
public:
  explicit LocalSocketTransport(QLocalSocket &socket) : m_socket(socket) {}

  void send(std::string_view data) override {
    const uint32_t size = data.size();
    m_socket.write(reinterpret_cast<const char *>(&size), sizeof(size));
    m_socket.write(data.data(), data.size());
  }

private:
  QLocalSocket &m_socket;
};

static bool isVerboseLogging() {
  static const bool enabled = qEnvironmentVariableIsSet("VICINAE_BROWSER_LOG");
  return enabled;
}

static constexpr glz::opts LENIENT_JSON{.error_on_unknown_keys = false};

template <typename T, typename Fn>
static void relayPush(std::string_view method, std::string_view jsonStr, Fn &&ipcCall) {
  T payload;
  if (auto err = glz::read<LENIENT_JSON>(payload, jsonStr)) {
    std::println(std::cerr, "Failed to parse {}: {}", method, glz::format_error(err));
    return;
  }
  ipcCall(payload, [method](auto res) {
    if (!res) std::println(std::cerr, "{} failed: {}", method, res.error());
  });
}

struct NativeRequest {
  int id;
  std::string method;
  glz::raw_json data;
};

struct ExtensionMessage {
  std::optional<int> id;
  std::string method;
  glz::raw_json data;
  glz::raw_json result;
  std::optional<std::string> error;
};

// Requests sent to the browser extension through native messaging
class ExtensionPort {
  using ResponseHandler = std::function<void(std::expected<std::string_view, std::string>)>;

public:
  template <typename T> void request(std::string_view method, const auto &data, ipc::Responder<T> respond) {
    std::string dataJson;
    if (auto err = glz::write_json(data, dataJson)) {
      respond(std::unexpected(glz::format_error(err)));
      return;
    }

    const int id = m_nextId++;
    std::string buf;
    if (auto err =
            glz::write_json(NativeRequest{.id = id, .method = std::string{method}, .data = dataJson}, buf)) {
      respond(std::unexpected(glz::format_error(err)));
      return;
    }

    m_pending.insert({id, [respond = std::move(respond)](std::expected<std::string_view, std::string> data) {
                        if (!data) {
                          respond(std::unexpected(std::move(data).error()));
                          return;
                        }

                        if constexpr (std::is_void_v<T>) {
                          respond({});
                        } else {
                          T value;
                          if (auto err = glz::read<LENIENT_JSON>(value, *data)) {
                            respond(std::unexpected(glz::format_error(err)));
                            return;
                          }
                          respond(std::move(value));
                        }
                      }});

    sendToExtension(buf);
  }

  // Returns false if the message is not a response to one of our requests
  bool handleResponse(const ExtensionMessage &msg) {
    if (!msg.method.empty() || !msg.id) return false;

    const auto it = m_pending.find(*msg.id);
    if (it == m_pending.end()) return true;

    const auto handler = std::move(it->second);
    m_pending.erase(it);

    if (msg.error) {
      handler(std::unexpected(*msg.error));
    } else {
      handler(msg.result.str);
    }

    return true;
  }

private:
  std::unordered_map<int, ResponseHandler> m_pending;
  int m_nextId = 0;
};

static bool readExact(char *buf, size_t size) {
  size_t off = 0;

  while (off < size) {
    const size_t rc = std::fread(buf + off, 1, size - off, stdin);
    if (rc == 0) return false;
    off += rc;
  }

  return true;
}

int main(int ac, char **av) {
#ifdef _WIN32
  // CRLF translation corrupts the length-prefixed framing
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
  const bool tty = _isatty(_fileno(stdin));
#else
  const bool tty = isatty(STDIN_FILENO);
#endif

  if (tty) {
    std::println(
        std::cerr,
        "This executable is meant to be started by the vicinae browser extension using native host messaging "
        "(https://developer.mozilla.org/en-US/docs/Mozilla/Add-ons/WebExtensions/Native_messaging). Do not "
        "start manually.");
    return 1;
  }

  // Chrome passes extra arguments (--parent-window=, the extension origin); ignore them
  QCoreApplication app(ac, av);

  QLocalSocket socket;
  socket.connectToServer(QString::fromStdString(vicinae::serverSocketName()));

  if (!socket.waitForConnected(CONNECT_TIMEOUT_MS)) {
    std::println(std::cerr, "Failed to connect to vicinae server: {}", socket.errorString().toStdString());
    return 1;
  }

  LocalSocketTransport transport(socket);
  ipc::RpcTransport rpc(transport);
  ipc::Client client(rpc);

  ExtensionPort port;

  client.ipc().onBrowserFocusTab([&](const int32_t &tabId, ipc::Responder<void> respond) {
    port.request("browser/focus-tab", ipc::Ipc_browserFocusTab_Params{.tabId = tabId}, std::move(respond));
  });

  client.ipc().onBrowserCloseTab([&](const int32_t &tabId, ipc::Responder<void> respond) {
    port.request("browser/close-tab", ipc::Ipc_browserCloseTab_Params{.tabId = tabId}, std::move(respond));
  });

  client.ipc().onBrowserCloseTabs([&](const std::vector<int32_t> &tabIds, ipc::Responder<void> respond) {
    port.request("browser/close-tabs", ipc::Ipc_browserCloseTabs_Params{.tabIds = tabIds},
                 std::move(respond));
  });

  client.ipc().onBrowserCreateTab([&](const std::string &url, const std::optional<int32_t> &windowId,
                                      const std::optional<bool> &active,
                                      ipc::Responder<ipc::BrowserTabInfo> respond) {
    port.request("browser/create-tab",
                 ipc::Ipc_browserCreateTab_Params{.url = url, .windowId = windowId, .active = active},
                 std::move(respond));
  });

  client.ipc().onBrowserUpdateTab([&](const int32_t &tabId, const std::optional<bool> &pinned,
                                      const std::optional<bool> &muted,
                                      const std::optional<bool> &autoDiscardable,
                                      ipc::Responder<void> respond) {
    port.request("browser/update-tab",
                 ipc::Ipc_browserUpdateTab_Params{
                     .tabId = tabId, .pinned = pinned, .muted = muted, .autoDiscardable = autoDiscardable},
                 std::move(respond));
  });

  client.ipc().onBrowserDuplicateTab([&](const int32_t &tabId, ipc::Responder<ipc::BrowserTabInfo> respond) {
    port.request("browser/duplicate-tab", ipc::Ipc_browserDuplicateTab_Params{.tabId = tabId},
                 std::move(respond));
  });

  client.ipc().onBrowserReloadTab(
      [&](const int32_t &tabId, const bool &bypassCache, ipc::Responder<void> respond) {
        port.request("browser/reload-tab",
                     ipc::Ipc_browserReloadTab_Params{.tabId = tabId, .bypassCache = bypassCache},
                     std::move(respond));
      });

  client.ipc().onBrowserDiscardTab([&](const int32_t &tabId, ipc::Responder<void> respond) {
    port.request("browser/discard-tab", ipc::Ipc_browserDiscardTab_Params{.tabId = tabId},
                 std::move(respond));
  });

  client.ipc().onBrowserMoveTab([&](const int32_t &tabId, const std::optional<int32_t> &windowId,
                                    const int32_t &index, ipc::Responder<void> respond) {
    port.request("browser/move-tab",
                 ipc::Ipc_browserMoveTab_Params{.tabId = tabId, .windowId = windowId, .index = index},
                 std::move(respond));
  });

  client.ipc().onBrowserSetTabTitle(
      [&](const int32_t &tabId, const std::string &title, ipc::Responder<void> respond) {
        port.request("browser/set-tab-title",
                     ipc::Ipc_browserSetTabTitle_Params{.tabId = tabId, .title = title}, std::move(respond));
      });

  client.ipc().onBrowserNavigateTab([&](const int32_t &tabId, const std::string &url,
                                        const std::optional<bool> &focus, ipc::Responder<void> respond) {
    port.request("browser/navigate-tab",
                 ipc::Ipc_browserNavigateTab_Params{.tabId = tabId, .url = url, .focus = focus},
                 std::move(respond));
  });

  client.ipc().onBrowserActivateTabOnly([&](const int32_t &tabId, ipc::Responder<void> respond) {
    port.request("browser/activate-tab-only", ipc::Ipc_browserActivateTabOnly_Params{.tabId = tabId},
                 std::move(respond));
  });

  client.ipc().onBrowserToggleFocusPopup([&](const int32_t &tabId, ipc::Responder<std::string> respond) {
    port.request("browser/toggle-focus-popup", ipc::Ipc_browserToggleFocusPopup_Params{.tabId = tabId},
                 std::move(respond));
  });

  client.ipc().onBrowserCreateWindow([&](const std::vector<std::string> &urls, const bool &incognito,
                                         const std::string &windowType, const bool &focused,
                                         ipc::Responder<ipc::BrowserWindowInfo> respond) {
    port.request("browser/create-window",
                 ipc::Ipc_browserCreateWindow_Params{
                     .urls = urls, .incognito = incognito, .windowType = windowType, .focused = focused},
                 std::move(respond));
  });

  client.ipc().onBrowserFocusWindow([&](const int32_t &windowId, ipc::Responder<void> respond) {
    port.request("browser/focus-window", ipc::Ipc_browserFocusWindow_Params{.windowId = windowId},
                 std::move(respond));
  });

  client.ipc().onBrowserCloseWindow([&](const int32_t &windowId, ipc::Responder<void> respond) {
    port.request("browser/close-window", ipc::Ipc_browserCloseWindow_Params{.windowId = windowId},
                 std::move(respond));
  });

  client.ipc().onBrowserMergeWindows([&](const int32_t &targetWindowId, ipc::Responder<void> respond) {
    port.request("browser/merge-windows",
                 ipc::Ipc_browserMergeWindows_Params{.targetWindowId = targetWindowId}, std::move(respond));
  });

  client.ipc().onBrowserGetTabGroups([&](ipc::Responder<std::vector<ipc::BrowserTabGroupInfo>> respond) {
    port.request("browser/get-tab-groups", ipc::Ipc_browserGetTabGroups_Params{}, std::move(respond));
  });

  client.ipc().onBrowserGroupTabs(
      [&](const std::vector<int32_t> &tabIds, const std::optional<int32_t> &groupId,
          const std::optional<std::string> &title, const std::optional<std::string> &color,
          ipc::Responder<int32_t> respond) {
        port.request("browser/group-tabs",
                     ipc::Ipc_browserGroupTabs_Params{
                         .tabIds = tabIds, .groupId = groupId, .title = title, .color = color},
                     std::move(respond));
      });

  client.ipc().onBrowserUngroupTabs([&](const std::vector<int32_t> &tabIds, ipc::Responder<void> respond) {
    port.request("browser/ungroup-tabs", ipc::Ipc_browserUngroupTabs_Params{.tabIds = tabIds},
                 std::move(respond));
  });

  client.ipc().onBrowserUpdateTabGroup([&](const int32_t &groupId, const std::optional<std::string> &title,
                                           const std::optional<std::string> &color,
                                           const std::optional<bool> &collapsed,
                                           ipc::Responder<void> respond) {
    port.request("browser/update-tab-group",
                 ipc::Ipc_browserUpdateTabGroup_Params{
                     .groupId = groupId, .title = title, .color = color, .collapsed = collapsed},
                 std::move(respond));
  });

  client.ipc().onBrowserMoveTabGroup([&](const int32_t &groupId, const std::optional<int32_t> &windowId,
                                         const int32_t &index, ipc::Responder<void> respond) {
    port.request(
        "browser/move-tab-group",
        ipc::Ipc_browserMoveTabGroup_Params{.groupId = groupId, .windowId = windowId, .index = index},
        std::move(respond));
  });

  client.ipc().onBrowserGetBookmarks([&](ipc::Responder<std::vector<ipc::BrowserBookmarkInfo>> respond) {
    port.request("browser/get-bookmarks", ipc::Ipc_browserGetBookmarks_Params{}, std::move(respond));
  });

  client.ipc().onBrowserCreateBookmark([&](const std::optional<std::string> &parentId,
                                           const std::string &title, const std::optional<std::string> &url,
                                           ipc::Responder<ipc::BrowserBookmarkInfo> respond) {
    port.request("browser/create-bookmark",
                 ipc::Ipc_browserCreateBookmark_Params{.parentId = parentId, .title = title, .url = url},
                 std::move(respond));
  });

  client.ipc().onBrowserUpdateBookmark([&](const std::string &id, const std::string &title,
                                           const std::optional<std::string> &url,
                                           ipc::Responder<void> respond) {
    port.request("browser/update-bookmark",
                 ipc::Ipc_browserUpdateBookmark_Params{.id = id, .title = title, .url = url},
                 std::move(respond));
  });

  client.ipc().onBrowserMoveBookmark([&](const std::string &id, const std::string &parentId,
                                         const std::optional<int32_t> &index, ipc::Responder<void> respond) {
    port.request("browser/move-bookmark",
                 ipc::Ipc_browserMoveBookmark_Params{.id = id, .parentId = parentId, .index = index},
                 std::move(respond));
  });

  client.ipc().onBrowserRemoveBookmark([&](const std::string &bookmarkId, ipc::Responder<void> respond) {
    port.request("browser/remove-bookmark", ipc::Ipc_browserRemoveBookmark_Params{.bookmarkId = bookmarkId},
                 std::move(respond));
  });

  client.ipc().onBrowserSearchHistory([&](const std::string &query, const int32_t &maxResults,
                                          ipc::Responder<std::vector<ipc::BrowserHistoryItemInfo>> respond) {
    port.request("browser/search-history",
                 ipc::Ipc_browserSearchHistory_Params{.query = query, .maxResults = maxResults},
                 std::move(respond));
  });

  client.ipc().onBrowserRemoveHistoryUrl([&](const std::string &url, ipc::Responder<void> respond) {
    port.request("browser/remove-history-url", ipc::Ipc_browserRemoveHistoryUrl_Params{.url = url},
                 std::move(respond));
  });

  client.ipc().onBrowserClearHistory([&](ipc::Responder<void> respond) {
    port.request("browser/clear-history", ipc::Ipc_browserClearHistory_Params{}, std::move(respond));
  });

  client.ipc().onBrowserClearHistoryRange(
      [&](const double &startTime, const double &endTime, ipc::Responder<void> respond) {
        port.request("browser/clear-history-range",
                     ipc::Ipc_browserClearHistoryRange_Params{.startTime = startTime, .endTime = endTime},
                     std::move(respond));
      });

  client.ipc().onBrowserSearchDownloads([&](const std::string &query, const int32_t &limit,
                                            ipc::Responder<std::vector<ipc::BrowserDownloadInfo>> respond) {
    port.request("browser/search-downloads",
                 ipc::Ipc_browserSearchDownloads_Params{.query = query, .limit = limit}, std::move(respond));
  });

  client.ipc().onBrowserPauseDownload([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/pause-download", ipc::Ipc_browserPauseDownload_Params{.downloadId = downloadId},
                 std::move(respond));
  });

  client.ipc().onBrowserResumeDownload([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/resume-download", ipc::Ipc_browserResumeDownload_Params{.downloadId = downloadId},
                 std::move(respond));
  });

  client.ipc().onBrowserCancelDownload([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/cancel-download", ipc::Ipc_browserCancelDownload_Params{.downloadId = downloadId},
                 std::move(respond));
  });

  client.ipc().onBrowserEraseDownload([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/erase-download", ipc::Ipc_browserEraseDownload_Params{.downloadId = downloadId},
                 std::move(respond));
  });

  client.ipc().onBrowserRemoveDownloadFile([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/remove-download-file",
                 ipc::Ipc_browserRemoveDownloadFile_Params{.downloadId = downloadId}, std::move(respond));
  });

  client.ipc().onBrowserOpenDownload([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/open-download", ipc::Ipc_browserOpenDownload_Params{.downloadId = downloadId},
                 std::move(respond));
  });

  client.ipc().onBrowserShowDownload([&](const int32_t &downloadId, ipc::Responder<void> respond) {
    port.request("browser/show-download", ipc::Ipc_browserShowDownload_Params{.downloadId = downloadId},
                 std::move(respond));
  });

  client.ipc().onBrowserGetRecentlyClosed(
      [&](const int32_t &maxResults, ipc::Responder<std::vector<ipc::BrowserSessionEntryInfo>> respond) {
        port.request("browser/get-recently-closed",
                     ipc::Ipc_browserGetRecentlyClosed_Params{.maxResults = maxResults}, std::move(respond));
      });

  client.ipc().onBrowserRestoreSession([&](const std::string &sessionId, ipc::Responder<void> respond) {
    port.request("browser/restore-session", ipc::Ipc_browserRestoreSession_Params{.sessionId = sessionId},
                 std::move(respond));
  });

  client.ipc().onBrowserQueryReadingList(
      [&](ipc::Responder<std::vector<ipc::BrowserReadingListItemInfo>> respond) {
        port.request("browser/query-reading-list", ipc::Ipc_browserQueryReadingList_Params{},
                     std::move(respond));
      });

  client.ipc().onBrowserAddReadingListEntry([&](const std::string &url, const std::string &title,
                                                ipc::Responder<void> respond) {
    port.request("browser/add-reading-list",
                 ipc::Ipc_browserAddReadingListEntry_Params{.url = url, .title = title}, std::move(respond));
  });

  client.ipc().onBrowserUpdateReadingListEntry(
      [&](const std::string &url, const bool &hasBeenRead, ipc::Responder<void> respond) {
        port.request("browser/update-reading-list",
                     ipc::Ipc_browserUpdateReadingListEntry_Params{.url = url, .hasBeenRead = hasBeenRead},
                     std::move(respond));
      });

  client.ipc().onBrowserRemoveReadingListEntry([&](const std::string &url, ipc::Responder<void> respond) {
    port.request("browser/remove-reading-list", ipc::Ipc_browserRemoveReadingListEntry_Params{.url = url},
                 std::move(respond));
  });

  client.ipc().onBrowserGetMediaSessions([&](ipc::Responder<std::vector<ipc::BrowserMediaItemInfo>> respond) {
    port.request("browser/get-media-sessions", ipc::Ipc_browserGetMediaSessions_Params{}, std::move(respond));
  });

  client.ipc().onBrowserControlMedia([&](const int32_t &tabId, const std::string &action,
                                         const std::optional<double> &value,
                                         ipc::Responder<std::vector<ipc::BrowserMediaItemInfo>> respond) {
    port.request("browser/control-media",
                 ipc::Ipc_browserControlMedia_Params{.tabId = tabId, .action = action, .value = value},
                 std::move(respond));
  });

  client.ipc().onBrowserFocusTabAndSearch([&](const int32_t &tabId, const std::string &query,
                                              const bool &submit, ipc::Responder<void> respond) {
    port.request("browser/focus-tab-search",
                 ipc::Ipc_browserFocusTabAndSearch_Params{.tabId = tabId, .query = query, .submit = submit},
                 std::move(respond));
  });

  client.ipc().onBrowserScanPageInputs(
      [&](const int32_t &tabId, ipc::Responder<std::vector<ipc::BrowserPageInputInfo>> respond) {
        port.request("browser/scan-page-inputs", ipc::Ipc_browserScanPageInputs_Params{.tabId = tabId},
                     std::move(respond));
      });

  client.ipc().onBrowserExecutePageSearch([&](const int32_t &tabId, const std::string &inputId,
                                              const std::string &query, const bool &submit,
                                              ipc::Responder<void> respond) {
    port.request("browser/execute-page-search",
                 ipc::Ipc_browserExecutePageSearch_Params{
                     .tabId = tabId, .inputId = inputId, .query = query, .submit = submit},
                 std::move(respond));
  });

  client.ipc().onBrowserSearchDefault(
      [&](const std::string &query, const std::string &disposition, ipc::Responder<void> respond) {
        port.request("browser/search-default",
                     ipc::Ipc_browserSearchDefault_Params{.query = query, .disposition = disposition},
                     std::move(respond));
      });

  client.ipc().onBrowserResolveLucky(
      [&](const std::string &url, ipc::Responder<ipc::BrowserLuckyResult> respond) {
        port.request("browser/resolve-lucky", ipc::Ipc_browserResolveLucky_Params{.url = url},
                     std::move(respond));
      });

  client.ipc().onBrowserRequestPermission([&](const std::string &permission, ipc::Responder<void> respond) {
    port.request("browser/request-permission",
                 ipc::Ipc_browserRequestPermission_Params{.permission = permission}, std::move(respond));
  });

  // Handle messages from the browser extension (via stdin native messaging)
  auto handleExtensionMessage = [&](std::string_view message) {
    if (isVerboseLogging()) { std::println(std::cerr, "got message from extension: {}", message); }

    ExtensionMessage msg;
    if (auto err = glz::read<LENIENT_JSON>(msg, message)) {
      std::println(std::cerr, "Failed to parse extension message: {}", glz::format_error(err));
      return;
    }

    if (port.handleResponse(msg)) return;

    if (msg.method == "browser/init") {
      ipc::BrowserInitRequest req;
      // newer extensions may send fields this host does not know about yet
      if (auto err = glz::read<LENIENT_JSON>(req, msg.data.str)) {
        std::println(std::cerr, "Failed to parse browserInit: {}", glz::format_error(err));
        return;
      }
      auto initId = msg.id;
      client.ipc().browserInit(req, [initId](auto res) {
        if (!res) {
          std::println(std::cerr, "browserInit failed: {}", res.error());
          return;
        }
        if (initId) {
          std::string buf;
          if (auto err = glz::write_json(
                  glz::generic::object_t{{"id", *initId}, {"result", glz::generic::object_t{}}}, buf)) {
            std::println(std::cerr, "Failed to serialize browserInit response: {}", glz::format_error(err));
            return;
          }
          sendToExtension(buf);
        }
      });
    } else if (msg.method == "browser/tabs-changed") {
      relayPush<std::vector<ipc::BrowserTabInfo>>(
          msg.method, msg.data.str, [&](const auto &v, auto cb) { client.ipc().browserTabsChanged(v, cb); });
    } else if (msg.method == "browser/tab-delta") {
      relayPush<ipc::BrowserTabDelta>(msg.method, msg.data.str,
                                      [&](const auto &v, auto cb) { client.ipc().browserTabDelta(v, cb); });
    } else if (msg.method == "browser/windows-changed") {
      relayPush<std::vector<ipc::BrowserWindowInfo>>(msg.method, msg.data.str, [&](const auto &v, auto cb) {
        client.ipc().browserWindowsChanged(v, cb);
      });
    } else if (msg.method == "browser/tab-groups-changed") {
      relayPush<std::vector<ipc::BrowserTabGroupInfo>>(msg.method, msg.data.str, [&](const auto &v, auto cb) {
        client.ipc().browserTabGroupsChanged(v, cb);
      });
    } else if (msg.method == "browser/downloads-changed") {
      relayPush<std::vector<ipc::BrowserDownloadInfo>>(msg.method, msg.data.str, [&](const auto &v, auto cb) {
        client.ipc().browserDownloadsChanged(v, cb);
      });
    } else if (msg.method == "browser/bookmarks-changed") {
      client.ipc().browserBookmarksChanged([](auto res) {
        if (!res) std::println(std::cerr, "browserBookmarksChanged failed: {}", res.error());
      });
    } else if (msg.method == "browser/sessions-changed") {
      client.ipc().browserSessionsChanged([](auto res) {
        if (!res) std::println(std::cerr, "browserSessionsChanged failed: {}", res.error());
      });
    } else if (msg.method == "browser/media-changed") {
      relayPush<std::vector<ipc::BrowserMediaItemInfo>>(
          msg.method, msg.data.str, [&](const auto &v, auto cb) { client.ipc().browserMediaChanged(v, cb); });
    } else if (msg.method == "browser/permissions-changed") {
      relayPush<std::vector<std::string>>(msg.method, msg.data.str, [&](const auto &v, auto cb) {
        client.ipc().browserPermissionsChanged(v, cb);
      });
    }
  };

  // Listen for incoming events from vicinae server
  vicinae::FrameParser vicinaeFrame;

  vicinaeFrame.setHandler([&](std::string_view message) {
    if (isVerboseLogging()) { std::println(std::cerr, "got message from vicinae: {}", message); }
    if (auto res = client.route(message); !res) {
      std::println(std::cerr, "Failed to route vicinae message: {}", res.error());
    }
  });

  QObject::connect(&socket, &QLocalSocket::readyRead, [&] {
    const QByteArray data = socket.readAll();
    vicinaeFrame.feed(std::string_view(data.constData(), static_cast<size_t>(data.size())));
  });

  QObject::connect(&socket, &QLocalSocket::disconnected, [] {
    std::println(std::cerr, "The connection to the vicinae daemon broke, exiting...");
    QCoreApplication::quit();
  });

  // stdin cannot be watched asynchronously on Windows (anonymous pipe, no overlapped I/O),
  // so a blocking reader thread is used on all platforms
  std::thread([&app, &handleExtensionMessage] {
    for (;;) {
      uint32_t size = 0;
      if (!readExact(reinterpret_cast<char *>(&size), sizeof(size))) break;
      if (size == 0 || size > MAX_MESSAGE_SIZE) break;

      std::string body(size, '\0');
      if (!readExact(body.data(), body.size())) break;

      QMetaObject::invokeMethod(
          &app, [&handleExtensionMessage, msg = std::move(body)] { handleExtensionMessage(msg); },
          Qt::QueuedConnection);
    }

    QMetaObject::invokeMethod(
        &app,
        [] {
          std::println(std::cerr, "extension input closed, exiting...");
          QCoreApplication::quit();
        },
        Qt::QueuedConnection);
  }).detach();

  std::println(std::cerr, "Listening for messages...");

  const int rc = app.exec();

  std::println(std::cerr, "Native host is exiting.");
  // the reader thread may still be blocked in fread; skip teardown it could race with
  std::_Exit(rc);
}
