// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "WebView2Host.h"

#include "win.h"

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QShowEvent>
#include <QStandardPaths>
#include <QString>

#include <atomic>
#include <functional>
#include <string>

#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wpedantic"
#	pragma GCC diagnostic ignored "-Wconversion"
#	pragma GCC diagnostic ignored "-Wsign-conversion"
#endif
#include <WebView2.h>
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif

namespace {

class RefCountedUnknown {
public:
	ULONG addRef() { return m_ref.fetch_add(1, std::memory_order_relaxed) + 1; }
	ULONG release(void (*destroy)(void *), void *self) {
		const ULONG value = m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1;
		if (value == 0) {
			destroy(self);
		}
		return value;
	}

private:
	std::atomic< ULONG > m_ref{ 1 };
};

class EnvironmentCompletedHandler : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler {
public:
	using Callback = std::function< void(HRESULT, ICoreWebView2Environment *) >;
	explicit EnvironmentCompletedHandler(Callback callback) : m_callback(std::move(callback)) {}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
		if (!ppv) {
			return E_POINTER;
		}
		if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler) {
			*ppv = static_cast< ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler * >(this);
			AddRef();
			return S_OK;
		}
		*ppv = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() override { return m_ref.addRef(); }
	ULONG STDMETHODCALLTYPE Release() override {
		return m_ref.release([](void *self) { delete static_cast< EnvironmentCompletedHandler * >(self); }, this);
	}

	HRESULT STDMETHODCALLTYPE Invoke(HRESULT errorCode, ICoreWebView2Environment *environment) override {
		if (m_callback) {
			m_callback(errorCode, environment);
		}
		return S_OK;
	}

private:
	RefCountedUnknown m_ref;
	Callback m_callback;
};

class ControllerCompletedHandler : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler {
public:
	using Callback = std::function< void(HRESULT, ICoreWebView2Controller *) >;
	explicit ControllerCompletedHandler(Callback callback) : m_callback(std::move(callback)) {}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
		if (!ppv) {
			return E_POINTER;
		}
		if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler) {
			*ppv = static_cast< ICoreWebView2CreateCoreWebView2ControllerCompletedHandler * >(this);
			AddRef();
			return S_OK;
		}
		*ppv = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() override { return m_ref.addRef(); }
	ULONG STDMETHODCALLTYPE Release() override {
		return m_ref.release([](void *self) { delete static_cast< ControllerCompletedHandler * >(self); }, this);
	}

	HRESULT STDMETHODCALLTYPE Invoke(HRESULT errorCode, ICoreWebView2Controller *controller) override {
		if (m_callback) {
			m_callback(errorCode, controller);
		}
		return S_OK;
	}

private:
	RefCountedUnknown m_ref;
	Callback m_callback;
};

using CreateEnvironmentWithOptionsFn = HRESULT(STDMETHODCALLTYPE *)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions *,
																	ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *);

CreateEnvironmentWithOptionsFn loadCreateEnvironment() {
	static CreateEnvironmentWithOptionsFn fn = nullptr;
	static bool attempted                    = false;
	if (attempted) {
		return fn;
	}
	attempted = true;

	QStringList candidates;
	const QString appDir = QCoreApplication::applicationDirPath();
	candidates << QDir(appDir).filePath(QStringLiteral("WebView2Loader.dll"));
	candidates << QStringLiteral("WebView2Loader.dll");

	HMODULE module = nullptr;
	for (const QString &path : candidates) {
		module = LoadLibraryW(reinterpret_cast< LPCWSTR >(path.utf16()));
		if (module) {
			break;
		}
	}
	if (!module) {
		return nullptr;
	}

	fn = reinterpret_cast< CreateEnvironmentWithOptionsFn >(
		GetProcAddress(module, "CreateCoreWebView2EnvironmentWithOptions"));
	return fn;
}

QString errorMessage(HRESULT hr) {
	return QStringLiteral("WebView2 error 0x%1").arg(static_cast< quint32 >(hr), 8, 16, QLatin1Char('0'));
}

} // namespace

WebView2Host::WebView2Host(QWidget *parent) : QWidget(parent) {
	setAttribute(Qt::WA_NativeWindow, true);
	setAttribute(Qt::WA_DontCreateNativeAncestors, true);
	setMinimumSize(160, 120);
}

WebView2Host::~WebView2Host() {
	m_alive = false;
	releaseWebView();
}

bool WebView2Host::isReady() const {
	return m_webView != nullptr;
}

void WebView2Host::navigate(const QUrl &url) {
	m_pendingUrl = url;
	if (!url.isValid() || !m_webView) {
		return;
	}
	const std::wstring target = url.toString().toStdWString();
	m_webView->Navigate(target.c_str());
}

void WebView2Host::reload() {
	if (m_webView) {
		m_webView->Reload();
		return;
	}
	if (m_pendingUrl.isValid()) {
		navigate(m_pendingUrl);
	}
}

void WebView2Host::showEvent(QShowEvent *event) {
	QWidget::showEvent(event);
	start();
}

void WebView2Host::resizeEvent(QResizeEvent *event) {
	QWidget::resizeEvent(event);
	updateBounds();
}

bool WebView2Host::event(QEvent *event) {
	if (event->type() == QEvent::WinIdChange && m_controller) {
		m_controller->put_ParentWindow(reinterpret_cast< HWND >(winId()));
		updateBounds();
	}
	return QWidget::event(event);
}

void WebView2Host::start() {
	if (m_started) {
		return;
	}
	m_started = true;
	(void) winId();

	auto *create = loadCreateEnvironment();
	if (!create) {
		emit loadFailed(tr("WebView2Loader.dll was not found next to mumble.exe."));
		return;
	}

	const QString dataRoot =
		QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/WebView2");
	QDir().mkpath(dataRoot);
	const std::wstring userData = QDir::toNativeSeparators(dataRoot).toStdWString();

	auto *handler = new EnvironmentCompletedHandler([this](HRESULT hr, ICoreWebView2Environment *environment) {
		onEnvironmentCreated(hr, environment);
	});
	const HRESULT hr = create(nullptr, userData.c_str(), nullptr, handler);
	handler->Release();
	if (FAILED(hr)) {
		m_started = false;
		emit loadFailed(errorMessage(hr));
	}
}

void WebView2Host::onEnvironmentCreated(long errorCode, ICoreWebView2Environment *environment) {
	if (!m_alive) {
		return;
	}
	if (FAILED(errorCode) || !environment) {
		emit loadFailed(errorMessage(errorCode));
		return;
	}

	m_environment = environment;
	m_environment->AddRef();

	auto *handler = new ControllerCompletedHandler([this](HRESULT hr, ICoreWebView2Controller *controller) {
		onControllerCreated(hr, controller);
	});
	const HRESULT hr =
		m_environment->CreateCoreWebView2Controller(reinterpret_cast< HWND >(winId()), handler);
	handler->Release();
	if (FAILED(hr)) {
		emit loadFailed(errorMessage(hr));
	}
}

void WebView2Host::onControllerCreated(long errorCode, ICoreWebView2Controller *controller) {
	if (!m_alive) {
		return;
	}
	if (FAILED(errorCode) || !controller) {
		emit loadFailed(errorMessage(errorCode));
		return;
	}

	m_controller = controller;
	m_controller->AddRef();
	m_controller->put_IsVisible(TRUE);
	if (FAILED(m_controller->get_CoreWebView2(&m_webView)) || !m_webView) {
		emit loadFailed(tr("Failed to create the WebView2 view."));
		return;
	}

	updateBounds();
	if (m_pendingUrl.isValid()) {
		navigate(m_pendingUrl);
	}
	emit initialized();
}

void WebView2Host::updateBounds() {
	if (!m_controller) {
		return;
	}
	RECT bounds{};
	GetClientRect(reinterpret_cast< HWND >(winId()), &bounds);
	m_controller->put_Bounds(bounds);
}

void WebView2Host::releaseWebView() {
	if (m_controller) {
		m_controller->Close();
		m_controller->Release();
		m_controller = nullptr;
	}
	if (m_webView) {
		m_webView->Release();
		m_webView = nullptr;
	}
	if (m_environment) {
		m_environment->Release();
		m_environment = nullptr;
	}
}
