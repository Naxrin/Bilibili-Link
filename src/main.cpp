#include <Geode/Geode.hpp>
#include <Geode/modify/MyStuffPopup.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <regex>

using namespace geode::prelude;

class $modify(BilibiliStuffPopup, MyStuffPopup) {

	bool init(GJUserScore* score) {
		if (!MyStuffPopup::init(score))
			return false;

		if (!score || score->m_customString.empty())
			return true;

		// digits only, no spaces or other characters
		static std::regex const pattern(R"(^\d+$)");
		if (!std::regex_match(score->m_customString, pattern))
			return true;

		auto menu = m_buttonMenu;
		if (!menu || menu->getChildByID("bilibili-button"_spr))
			return true;

		auto sprite = CCSprite::create("bilibili.png"_spr);

		// match the size of the game's social icons
		auto size = sprite->getContentSize();
		sprite->setScale(32.f / std::max(size.width, size.height));

		auto button = CCMenuItemSpriteExtra::create(
			sprite, this, menu_selector(BilibiliStuffPopup::onBilibili)
		);
		button->setID("bilibili-button"_spr);
		button->setTag(114514);
		button->setSizeMult(1.2f);
		menu->addChild(button);

		this->updateSocialsLayout();
		return true;
	}

	void updateSocialsLayout() {
		auto menu = m_buttonMenu;
		if (!menu) return;

		auto biliButton = menu->getChildByID("bilibili-button"_spr);
		auto items = CCArray::create();

		for (auto child : CCArrayExt<CCNode*>(menu->getChildren())) {
			if (child == biliButton) continue;
			if (!typeinfo_cast<CCMenuItemSpriteExtra*>(child)) continue;
			if (isSpriteFrameName(child, "GJ_closeBtn_001.png")) continue;
			items->addObject(child);
		}

		// bilibili goes last, on the right
		if (biliButton)
		items->addObject(biliButton);

		auto winSize = CCDirector::sharedDirector()->getWinSize();
		auto position = menu->convertToNodeSpace({winSize.width / 2, winSize.height / 2 - 10.f});
		GameToolbox::alignItemsHorisontally(items, 9.f, position, false);
	}

	void onBilibili(CCObject*) {
		// safety check anyway
		if (!m_score) return;

		CCApplication::sharedApplication()->openURL(
			fmt::format("https://space.bilibili.com/{}", m_score->m_customString).c_str()
		);
	}
};

class EternallunaPopup : public geode::Popup {
protected:
	int m_page = 0;
	cocos2d::CCSprite* m_image = nullptr;
	geode::Button* m_prevBtn = nullptr;
	geode::Button* m_nextBtn = nullptr;

	static std::string getPageSprite(int page) {
		// these images are packaged as plain files, not as sprites
		return Mod::get()->expandSpriteName(fmt::format("ppt-{}.png", page + 1));
	}

	void setArrowEnabled(geode::Button* button, bool enabled) {
		button->setEnabled(enabled);
		if (auto node = typeinfo_cast<cocos2d::CCNodeRGBA*>(button->getDisplayNode())) {
			node->setOpacity(enabled ? 255 : 90);
		}
	}

	void showPage(int page) {
		if (page < 0 || page >= 4) return;

		if (this->m_image) {
			this->m_image->removeFromParent();
			this->m_image = nullptr;
		}

		this->m_page = page;

		this->m_image = CCSprite::create((fmt::format("ppt-{}.png"_spr, page + 1)).c_str());
		this->m_image->setScale(1.3f);
		this->m_mainLayer->addChildAtPosition(this->m_image, Anchor::Center, {0.f, 8.f});

		this->setArrowEnabled(this->m_prevBtn, page > 0);
		this->setArrowEnabled(this->m_nextBtn, page < 3);
	}

	void changePage(bool next) {
		this->showPage(this->m_page + (next ? 1 : -1));
	}

	bool init() {

		if (!this->Popup::init(420.0f, 280.0f)) return false;

		this->m_noElasticity = true;
		this->m_bgSprite->setVisible(false);
		this->m_closeBtn->setVisible(false);
		
		this->setOpacity(200.f);
		this->setTitle("How to become Eternalluna", "goldFont.fnt", .7f, 10.f);
		this->setID("eternalluna-popup"_spr);

		this->m_title->setPositionY(this->m_title->getPositionY() + 10.f);

		this->m_prevBtn = Button::createWithSpriteFrameName(
			"GJ_arrow_01_001.png",
			[this](Button*) { this->changePage(false); }
		);
		this->m_prevBtn->setScale(0.8f);

		auto nextSprite = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
		nextSprite->setFlipX(true);
		this->m_nextBtn = Button::createWithNode(
			nextSprite,
			[this](Button*) { this->changePage(true); }
		);
		this->m_nextBtn->setScale(0.8f);

		this->m_mainLayer->addChildAtPosition(this->m_prevBtn, Anchor::Center, {-227.f, 2.f});
		this->m_mainLayer->addChildAtPosition(this->m_nextBtn, Anchor::Center, {227.f, 2.f});

		auto okButton = Button::createWithNode(
			ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", .8f),
			[this](Button*) { this->onClose(nullptr); }
		);
		this->m_mainLayer->addChildAtPosition(okButton, Anchor::Bottom, {0.f, 10.f});
		this->showPage(0);

		return true;
	}

public:
	static EternallunaPopup* create() {
		auto popup = new EternallunaPopup();
		if (popup->init()) {
			popup->autorelease();
			return popup;
		}
		CC_SAFE_DELETE(popup);
		return nullptr;
	}
};

$on_mod(Loaded) {
	ButtonSettingPressedEventV3(Mod::get(), "how-to-become-eternalluna")
		.listen([](std::string_view buttonKey) {
			if (buttonKey == "open")
				EternallunaPopup::create()->show();
		}).leak();
}
