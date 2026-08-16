// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_CHATBUBBLEDELEGATE_H_
#define MUMBLE_MUMBLE_CHATBUBBLEDELEGATE_H_

#include <QStyledItemDelegate>

class ChatBubbleDelegate : public QStyledItemDelegate {
	Q_OBJECT
	Q_DISABLE_COPY(ChatBubbleDelegate)

public:
	explicit ChatBubbleDelegate(QObject *parent = nullptr);

	void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
	static constexpr int AvatarSize     = 36;
	static constexpr int HorizontalPad  = 12;
	static constexpr int VerticalPad    = 8;
	static constexpr int AvatarGap      = 8;
	static constexpr int BubblePadX     = 10;
	static constexpr int BubblePadY     = 8;
	static constexpr int BubbleRadius   = 8;
	static constexpr int NameToBubble   = 4;

	int availableWidth(const QStyleOptionViewItem &option) const;
	int maxBubbleInnerWidth(int viewWidth) const;
};
#endif
