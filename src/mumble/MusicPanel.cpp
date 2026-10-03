// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "MusicPanel.h"

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QUrl>
#include <QVBoxLayout>

#ifdef USE_WEBENGINE
#	include <QWebEngineSettings>
#	include <QWebEngineView>
#endif
#ifdef USE_WEBVIEW2
#	include "WebView2Host.h"
#endif

namespace {
const char *kStageStyle = R"(
#musicStage {
  background-color: #1b140c;
  border: 0;
  border-left: 3px solid #f0b429;
}
#musicStageHeader {
  background-color: #1b140c;
  border-bottom: 2px solid #f0b429;
}
#musicStageMark {
  background-color: #f0b429;
  color: #1b140c;
  font-size: 13px;
  font-weight: 800;
  padding: 2px 8px;
  border-radius: 4px;
}
#musicStageTitle {
  color: #f6c453;
  font-size: 20px;
  font-weight: 700;
  background: transparent;
}
#musicStageSubtitle {
  color: #d7c4a3;
  font-size: 11px;
  background: transparent;
}
QPushButton#musicReloadButton {
  background-color: #f0b429;
  color: #1b140c;
  font-weight: 700;
  font-size: 13px;
  padding: 6px 14px;
  border: none;
  border-radius: 6px;
}
QPushButton#musicReloadButton:hover {
  background-color: #ffd56a;
}
QPushButton#musicOpenButton {
  background-color: transparent;
  color: #f6c453;
  font-weight: 600;
  font-size: 13px;
  padding: 6px 12px;
  border: 1px solid #8a6a24;
  border-radius: 6px;
}
QPushButton#musicOpenButton:hover {
  border-color: #f0b429;
  background-color: #2a2116;
}
#musicPlaceholder {
  background-color: #1b140c;
}
#musicPlaceholder QLabel {
  color: #f6c453;
  font-size: 14px;
  background: transparent;
}
)";
} // namespace

MusicPanel::MusicPanel(QWidget *parent) : QFrame(parent) {
	setObjectName(QLatin1String("musicStage"));
	setFrameShape(QFrame::NoFrame);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	setMinimumHeight(340);
	setStyleSheet(QString::fromUtf8(kStageStyle));

	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	buildHeader();

	m_stack = new QStackedWidget(this);
	m_stack->setObjectName(QLatin1String("musicStack"));
	m_stack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	root->addWidget(m_stack, 1);

#ifdef USE_WEBVIEW2
	m_webView2 = new WebView2Host(m_stack);
	connect(m_webView2, &WebView2Host::loadFailed, this, &MusicPanel::showBrowserFallback);
	m_stack->addWidget(m_webView2);
#elif defined(USE_WEBENGINE)
	m_webView = new QWebEngineView(m_stack);
	m_webView->settings()->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
	m_webView->settings()->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
	m_stack->addWidget(m_webView);
#else
	setupPlaceholder(
		tr("No embedded browser is available in this build.\nThe music panel will open in your system browser."));
#endif
}

void MusicPanel::buildHeader() {
	auto *header = new QWidget(this);
	header->setObjectName(QLatin1String("musicStageHeader"));
	header->setFixedHeight(60);

	auto *layout = new QHBoxLayout(header);
	layout->setContentsMargins(14, 8, 12, 8);
	layout->setSpacing(12);

	auto *mark = new QLabel(tr("点歌"), header);
	mark->setObjectName(QLatin1String("musicStageMark"));
	mark->setAlignment(Qt::AlignCenter);

	auto *titles = new QVBoxLayout();
	titles->setSpacing(0);
	auto *title = new QLabel(tr("点歌台"), header);
	title->setObjectName(QLatin1String("musicStageTitle"));
	auto *subtitle = new QLabel(tr("选歌、排队，房间里一起听"), header);
	subtitle->setObjectName(QLatin1String("musicStageSubtitle"));
	titles->addWidget(title);
	titles->addWidget(subtitle);

	auto *reloadButton = new QPushButton(tr("刷新"), header);
	reloadButton->setObjectName(QLatin1String("musicReloadButton"));
	reloadButton->setCursor(Qt::PointingHandCursor);
	connect(reloadButton, &QPushButton::clicked, this, &MusicPanel::reload);

	m_openButton = new QPushButton(tr("浏览器打开"), header);
	m_openButton->setObjectName(QLatin1String("musicOpenButton"));
	m_openButton->setCursor(Qt::PointingHandCursor);
	connect(m_openButton, &QPushButton::clicked, this, &MusicPanel::openInBrowser);

	layout->addWidget(mark, 0, Qt::AlignVCenter);
	layout->addLayout(titles, 1);
	layout->addWidget(reloadButton, 0, Qt::AlignVCenter);
	layout->addWidget(m_openButton, 0, Qt::AlignVCenter);

	static_cast< QVBoxLayout * >(this->layout())->addWidget(header);
}

void MusicPanel::setupPlaceholder(const QString &message) {
	if (!m_placeholder) {
		m_placeholder = new QWidget(m_stack);
		m_placeholder->setObjectName(QLatin1String("musicPlaceholder"));
		auto *layout = new QVBoxLayout(m_placeholder);
		layout->setContentsMargins(24, 24, 24, 24);
		m_placeholderLabel = new QLabel(m_placeholder);
		m_placeholderLabel->setWordWrap(true);
		m_placeholderLabel->setAlignment(Qt::AlignCenter);
		layout->addStretch();
		layout->addWidget(m_placeholderLabel);
		layout->addStretch();
		m_stack->addWidget(m_placeholder);
	}

	m_placeholderLabel->setText(message);
	m_stack->setCurrentWidget(m_placeholder);
}

void MusicPanel::showBrowserFallback(const QString &reason) {
	if (m_fallbackShown) {
		return;
	}
	m_fallbackShown = true;

	const QString message =
		tr("Unable to embed the music panel.\n%1\nThe page can still be opened in your system browser.").arg(reason);
	setupPlaceholder(message);

#ifdef USE_WEBVIEW2
	if (m_webView2) {
		m_stack->removeWidget(m_webView2);
		m_webView2->deleteLater();
		m_webView2 = nullptr;
	}
#endif
}

void MusicPanel::navigate(const QUrl &url) {
	m_url = url;
#ifdef USE_WEBVIEW2
	if (m_webView2 && url.isValid()) {
		m_webView2->navigate(url);
	}
#endif
#ifdef USE_WEBENGINE
	if (m_webView && url.isValid()) {
		m_webView->load(url);
	}
#endif
}

QUrl MusicPanel::currentUrl() const {
	return m_url;
}

void MusicPanel::openInBrowser() {
	if (m_url.isValid()) {
		QDesktopServices::openUrl(m_url);
	}
}

void MusicPanel::reload() {
	if (!m_url.isValid()) {
		return;
	}
#ifdef USE_WEBVIEW2
	if (m_webView2) {
		m_webView2->reload();
		return;
	}
#endif
#ifdef USE_WEBENGINE
	if (m_webView) {
		m_webView->load(m_url);
		return;
	}
#endif
	openInBrowser();
}
