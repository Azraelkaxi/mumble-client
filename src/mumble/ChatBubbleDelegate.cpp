// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "ChatBubbleDelegate.h"

#include "ChatModel.h"

#include <QAbstractItemView>
#include <QColor>
#include <QFontMetrics>
#include <QPainter>
#include <QPixmap>
#include <QTextDocument>
#include <QTextOption>
#include <QVariant>

#include <cmath>

namespace {
const QColor OwnBubbleColor(0x95, 0xEC, 0x69);
const QColor OtherBubbleColor(Qt::white);
const QColor NameColor(0x88, 0x88, 0x88);
const QColor SystemColor(0x99, 0x99, 0x99);

void setupDocument(QTextDocument &doc, const QString &html, int textWidth, const QFont &font) {
	QTextOption opt;
	opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
	doc.setDefaultTextOption(opt);
	doc.setDefaultFont(font);
	doc.setDocumentMargin(0);
	doc.setHtml(html);
	doc.setTextWidth(textWidth);
}
} // namespace

ChatBubbleDelegate::ChatBubbleDelegate(QObject *parent) : QStyledItemDelegate(parent) {
}

int ChatBubbleDelegate::availableWidth(const QStyleOptionViewItem &option) const {
	if (const QAbstractItemView *view = qobject_cast< const QAbstractItemView * >(option.widget)) {
		return view->viewport()->width();
	}
	return qMax(option.rect.width(), 200);
}

int ChatBubbleDelegate::maxBubbleInnerWidth(int viewWidth) const {
	const int reserved = HorizontalPad * 2 + AvatarSize + AvatarGap;
	const int usable   = qMax(80, viewWidth - reserved);
	return qMax(60, static_cast< int >(usable * 0.72));
}

void ChatBubbleDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
							   const QModelIndex &index) const {
	const auto type = static_cast< ChatEntry::Type >(index.data(ChatModel::TypeRole).toInt());
	const QRect rect = option.rect;

	painter->save();
	painter->setRenderHint(QPainter::Antialiasing);
	painter->setRenderHint(QPainter::TextAntialiasing);

	if (type == ChatEntry::Type::System) {
		const QString text = index.data(ChatModel::PlainRole).toString();
		QFont font         = option.font;
		font.setPixelSize(qMax(11, font.pixelSize() - 2));
		painter->setFont(font);
		painter->setPen(SystemColor);
		painter->drawText(rect.adjusted(HorizontalPad, 0, -HorizontalPad, 0),
						  Qt::AlignCenter | Qt::TextWordWrap, text);
		painter->restore();
		return;
	}

	const bool own          = index.data(ChatModel::OwnMessageRole).toBool();
	const bool isPrivate    = type == ChatEntry::Type::Private;
	const QString sender    = index.data(ChatModel::SenderNameRole).toString();
	const QString html      = index.data(ChatModel::HtmlRole).toString();
	const QPixmap avatar    = index.data(ChatModel::AvatarRole).value< QPixmap >();
	const int viewWidth     = rect.width();
	const int innerMax      = maxBubbleInnerWidth(viewWidth);

	QFont nameFont = option.font;
	nameFont.setPixelSize(qMax(11, nameFont.pixelSize() - 1));
	const QFontMetrics nameFm(nameFont);
	const int nameHeight = nameFm.height();

	QFont bodyFont = option.font;
	QTextDocument doc;
	setupDocument(doc, html.isEmpty() ? QStringLiteral("&nbsp;") : html, innerMax, bodyFont);
	const QSizeF docSize = doc.size();
	const int bubbleW    = qMin(innerMax, static_cast< int >(std::ceil(docSize.width()))) + BubblePadX * 2;
	const int bubbleH    = static_cast< int >(std::ceil(docSize.height())) + BubblePadY * 2;

	const int contentTop = rect.top() + VerticalPad;
	QRect avatarRect;
	QRect nameRect;
	QRect bubbleRect;

	if (own) {
		avatarRect = QRect(rect.right() - HorizontalPad - AvatarSize, contentTop, AvatarSize, AvatarSize);
		nameRect   = QRect(rect.left() + HorizontalPad, contentTop, avatarRect.left() - AvatarGap - rect.left() - HorizontalPad,
						 nameHeight);
		bubbleRect = QRect(avatarRect.left() - AvatarGap - bubbleW, contentTop + nameHeight + NameToBubble, bubbleW, bubbleH);
	} else {
		avatarRect = QRect(rect.left() + HorizontalPad, contentTop, AvatarSize, AvatarSize);
		nameRect   = QRect(avatarRect.right() + AvatarGap, contentTop,
						 rect.right() - HorizontalPad - (avatarRect.right() + AvatarGap), nameHeight);
		bubbleRect = QRect(avatarRect.right() + AvatarGap, contentTop + nameHeight + NameToBubble, bubbleW, bubbleH);
	}

	if (!avatar.isNull()) {
		painter->drawPixmap(avatarRect, avatar);
	} else {
		painter->setPen(Qt::NoPen);
		painter->setBrush(QColor(0x7B, 0xC0, 0x76));
		painter->drawEllipse(avatarRect);
	}

	painter->setFont(nameFont);
	painter->setPen(NameColor);
	QString nameText = sender;
	if (isPrivate) {
		nameText += QLatin1Char(' ');
		nameText += QObject::tr("[Private]");
	}
	painter->drawText(nameRect, own ? (Qt::AlignRight | Qt::AlignVCenter) : (Qt::AlignLeft | Qt::AlignVCenter),
					  nameFm.elidedText(nameText, Qt::ElideRight, nameRect.width()));

	painter->setPen(Qt::NoPen);
	painter->setBrush(own ? OwnBubbleColor : OtherBubbleColor);
	painter->drawRoundedRect(bubbleRect, BubbleRadius, BubbleRadius);

	painter->save();
	painter->translate(bubbleRect.left() + BubblePadX, bubbleRect.top() + BubblePadY);
	QRect clip(0, 0, bubbleRect.width() - BubblePadX * 2, bubbleRect.height() - BubblePadY * 2);
	doc.drawContents(painter, clip);
	painter->restore();

	painter->restore();
}

QSize ChatBubbleDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const {
	const int viewWidth = availableWidth(option);
	const auto type     = static_cast< ChatEntry::Type >(index.data(ChatModel::TypeRole).toInt());

	if (type == ChatEntry::Type::System) {
		QFont font = option.font;
		font.setPixelSize(qMax(11, font.pixelSize() - 2));
		const QFontMetrics fm(font);
		const QString text = index.data(ChatModel::PlainRole).toString();
		const QRect bound =
			fm.boundingRect(QRect(0, 0, qMax(80, viewWidth - HorizontalPad * 2), 1000), Qt::TextWordWrap, text);
		return QSize(viewWidth, bound.height() + VerticalPad * 2);
	}

	const QString html = index.data(ChatModel::HtmlRole).toString();
	const int innerMax = maxBubbleInnerWidth(viewWidth);

	QFont nameFont = option.font;
	nameFont.setPixelSize(qMax(11, nameFont.pixelSize() - 1));
	const int nameHeight = QFontMetrics(nameFont).height();

	QTextDocument doc;
	setupDocument(doc, html.isEmpty() ? QStringLiteral("&nbsp;") : html, innerMax, option.font);
	const int bubbleH = static_cast< int >(std::ceil(doc.size().height())) + BubblePadY * 2;

	const int contentH = nameHeight + NameToBubble + qMax(AvatarSize, bubbleH);
	return QSize(viewWidth, contentH + VerticalPad * 2);
}
