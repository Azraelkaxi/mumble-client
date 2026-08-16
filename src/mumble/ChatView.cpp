// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "ChatView.h"

#include "ChatBubbleDelegate.h"
#include "ChatModel.h"
#include "CustomElements.h"

#include <QAbstractItemView>
#include <QFrame>
#include <QLabel>
#include <QListView>
#include <QResizeEvent>
#include <QVBoxLayout>

ChatView::ChatView(ChatbarTextEdit *chatEdit, QWidget *parent)
	: QWidget(parent), m_model(new ChatModel(this)), m_chatEdit(chatEdit) {
	setObjectName(QLatin1String("ChatView"));

	m_header = new QLabel(this);
	m_header->setObjectName(QLatin1String("chatHeader"));
	m_header->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
	m_header->setText(tr("Not connected"));

	m_listView = new QListView(this);
	m_listView->setObjectName(QLatin1String("chatList"));
	m_listView->setModel(m_model);
	m_listView->setItemDelegate(new ChatBubbleDelegate(m_listView));
	m_listView->setSelectionMode(QAbstractItemView::NoSelection);
	m_listView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_listView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	m_listView->setUniformItemSizes(false);
	m_listView->setWordWrap(true);
	m_listView->setFocusPolicy(Qt::NoFocus);
	m_listView->setFrameShape(QFrame::NoFrame);
	m_listView->setSpacing(0);

	QWidget *inputContainer = new QWidget(this);
	inputContainer->setObjectName(QLatin1String("chatInputContainer"));
	QVBoxLayout *inputLayout = new QVBoxLayout(inputContainer);
	inputLayout->setContentsMargins(10, 8, 10, 10);
	inputLayout->setSpacing(0);
	if (m_chatEdit) {
		m_chatEdit->setParent(inputContainer);
		m_chatEdit->setMinimumHeight(48);
		inputLayout->addWidget(m_chatEdit);
	}

	QVBoxLayout *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	layout->addWidget(m_header);
	layout->addWidget(m_listView, 1);
	layout->addWidget(inputContainer);

	setStyleSheet(QStringLiteral(
		"#ChatView { background-color: #EDEDED; }"
		"#chatHeader { background-color: #F7F7F7; color: #191919; font-size: 15px; font-weight: 600; "
		"padding: 12px 16px; border-bottom: 1px solid #D9D9D9; }"
		"#chatList { background-color: #EDEDED; border: none; }"
		"#chatInputContainer { background-color: #FFFFFF; border-top: 1px solid #D9D9D9; }"));

	connect(m_model, &QAbstractItemModel::rowsInserted, this, &ChatView::onRowsInserted);
}

ChatModel *ChatView::model() const {
	return m_model;
}

ChatbarTextEdit *ChatView::chatEdit() const {
	return m_chatEdit;
}

void ChatView::setHeaderText(const QString &text) {
	m_header->setText(text);
}

void ChatView::resizeEvent(QResizeEvent *event) {
	QWidget::resizeEvent(event);
	m_listView->doItemsLayout();
}

void ChatView::scrollToBottom() {
	m_listView->scrollToBottom();
}

void ChatView::onRowsInserted(const QModelIndex &, int, int) {
	scrollToBottom();
}
