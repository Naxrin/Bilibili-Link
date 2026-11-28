#include <Geode/Geode.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/modify/MyStuffPopup.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/TextInput.hpp>

#define USER_DATA_API_EVENTS
#include <hiimjasmine00.user_data_api/Events.hpp>
#include <hiimjasmine00.user_data_api/UserDataAPI.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

using namespace geode::prelude;

namespace {
	// Social buttons in MyStuffPopup use these tags, in this order.
	constexpr std::array<std::string_view, 5> SOCIAL_BUTTON_IDS = {
		"youtube-button",
		"twitter-button",
		"twitch-button",
		"instagram-button",
		"tiktok-button",
	};

	constexpr std::array<const char*, 5> SOCIAL_BUTTON_FRAMES = {
		"gj_ytIcon_001.png",
		"gj_twIcon_001.png",
		"gj_twitchIcon_001.png",
		"gj_instaIcon_001.png",
		"gj_tiktokIcon_001.png",
	};

	constexpr std::string_view SAVED_UID_KEY = "bilibili-uid";

	bool isValidBilibiliUID(std::string_view uid) {
		return !uid.empty() && uid.size() <= 20 && std::ranges::all_of(uid, [](char c) {
			return c >= '0' && c <= '9';
		});
	}

	std::optional<std::string> bilibiliUIDFromJson(matjson::Value const& json) {
		if (json.isString()) {
			if (auto uid = json.asString(); uid.isOk()) {
				auto value = std::move(uid).unwrap();
				if (isValidBilibiliUID(value)) return value;
			}
			return std::nullopt;
		}

		if (json.isObject()) {
			auto const& id = json["uid"];
			if (id.isString()) {
				if (auto uid = id.asString(); uid.isOk()) {
					auto value = std::move(uid).unwrap();
					if (isValidBilibiliUID(value)) return value;
				}
			}
			else if (id.isNumber()) {
				if (auto uid = id.asUInt(); uid.isOk()) {
					auto value = fmt::format("{}", uid.unwrap());
					if (isValidBilibiliUID(value)) return value;
				}
			}
		}

		return std::nullopt;
	}

	std::optional<std::string> getBilibiliUID(GJUserScore* score) {
		auto data = user_data::get<matjson::Value>(score);
		if (data.isErr()) return std::nullopt;
		return bilibiliUIDFromJson(data.unwrap());
	}
}

class $modify(BilibiliStuffPopup, MyStuffPopup) {
	bool init(GJUserScore* score) {
		if (!MyStuffPopup::init(score)) return false;

		if (!score) return true;

		this->tryAddBilibiliButton(score);

		// Profile data is downloaded together with the profile request. If the
		// popup was opened before that finished, wait for the event instead of
		// doing nothing.
		if (user_data::downloading(score)) {
			auto self = WeakRef<BilibiliStuffPopup>(this);
			this->addEventListener(user_data::ProfileEvent(score->m_accountID), [self](GJUserScore* score) {
				if (auto popup = self.lock()) {
					popup->tryAddBilibiliButton(score);
				}
			});
		}

		return true;
	}

	void tryAddBilibiliButton(GJUserScore* score) {
		if (!score) return;
		if (auto uid = getBilibiliUID(score)) {
			this->addBilibiliButton(*uid);
		}
	}

	CCMenu* getSocialsMenu() {
		if (!m_mainLayer || !m_buttonMenu) return nullptr;

		if (auto menu = m_mainLayer->getChildByID("socials-menu")) {
			return static_cast<CCMenu*>(menu);
		}

		// Compatibility for Node IDs versions that do not provide MyStuffPopup
		// IDs yet. The social buttons are identified by the tags the game sets
		// on them, so the close button is never involved.
		auto menu = CCMenu::create();
		menu->setID("socials-menu");
		menu->setLayout(
			RowLayout::create()
				->setGap(9.f)
				->setAxisAlignment(AxisAlignment::Center)
				->setCrossAxisAlignment(AxisAlignment::Center)
				->setAutoScale(true)
		);

		auto winSize = CCDirector::get()->getWinSize();
		menu->setPosition({winSize.width / 2.f, winSize.height / 2.f - 10.f});
		menu->setContentSize({240.f, 34.f});
		menu->setZOrder(10);
		m_mainLayer->addChild(menu);

		for (int i = 0; ; ) {
			auto button = m_buttonMenu->getChildByType<CCMenuItemSpriteExtra>(i);
			if (!button) break;

			auto tag = button->getTag();
			bool isSocialButton = tag >= 0 && static_cast<size_t>(tag) < SOCIAL_BUTTON_IDS.size()
				// The close button has the default tag 0, so also check the icon.
				&& isSpriteFrameName(button, SOCIAL_BUTTON_FRAMES[tag]);

			if (!isSocialButton) {
				++i;
				continue;
			}

			if (button->getID().empty()) {
				button->setID(std::string(SOCIAL_BUTTON_IDS[tag]));
			}

			// Keep the button alive while it is not attached to a parent, and
			// do not advance the index: removing the button shifts the next
			// child to the same position.
			Ref<CCMenuItemSpriteExtra> buttonRef(button);
			button->removeFromParent();
			menu->addChild(button);
		}

		menu->updateLayout();
		handleTouchPriority(this);
		return menu;
	}

	void addBilibiliButton(std::string const& uid) {
		if (!isValidBilibiliUID(uid)) return;

		auto menu = this->getSocialsMenu();
		if (!menu) return;

		if (auto existing = menu->getChildByID("bilibili-button"_spr)) {
			// The download may finish after the popup was already built.
			existing->setUserObject("bilibili-uid"_spr, CCString::create(uid));
			return;
		}

		auto sprite = CCSprite::create("bilibili.png"_spr);
		if (!sprite) return;

		auto size = sprite->getContentSize();
		sprite->setScale(32.f / std::max(size.width, size.height));

		auto button = CCMenuItemSpriteExtra::create(
			sprite, this, menu_selector(BilibiliStuffPopup::onBilibili)
		);
		button->setID("bilibili-button"_spr);
		button->setSizeMult(1.2f);
		button->setUserObject("bilibili-uid"_spr, CCString::create(uid));
		menu->addChild(button);
		menu->updateLayout();
	}

	void onBilibili(CCObject* sender) {
		auto button = typeinfo_cast<CCMenuItemSpriteExtra*>(sender);
		auto uid = button ? typeinfo_cast<CCString*>(button->getUserObject("bilibili-uid"_spr)) : nullptr;
		if (!uid || !isValidBilibiliUID(uid->getCString())) return;

		CCApplication::sharedApplication()->openURL(
			fmt::format("https://space.bilibili.com/{}", uid->getCString()).c_str()
		);
	}
};

class BilibiliSetupPopup : public geode::Popup {
protected:
	TextInput* m_input = nullptr;

	bool init() {
		if (!this->Popup::init(320.f, 190.f)) return false;

		this->setTitle("Bilibili Link");
		this->setID("bilibili-setup-popup"_spr);

		auto info = CCLabelBMFont::create("Enter your numeric Bilibili UID", "bigFont.fnt");
		info->setScale(0.55f);
		m_mainLayer->addChildAtPosition(info, Anchor::Top, {0.f, -52.f});

		auto example = CCLabelBMFont::create("Example: 125321175", "bigFont.fnt");
		example->setScale(0.45f);
		example->setColor({170, 170, 170});
		m_mainLayer->addChildAtPosition(example, Anchor::Top, {0.f, -74.f});

		m_input = TextInput::create(240.f, "Bilibili UID", "bigFont.fnt");
		m_input->setCommonFilter(CommonFilter::Uint);
		m_input->setNumericMode(true);
		m_input->setMaxCharCount(20);
		m_input->setString(Mod::get()->getSavedValue<std::string>(SAVED_UID_KEY, ""));
		m_input->setEnterCallback([this](std::string const&) {
			this->onSave(nullptr);
		});
		m_mainLayer->addChildAtPosition(m_input, Anchor::Center, {0.f, -8.f});

		auto saveButton = CCMenuItemSpriteExtra::create(
			ButtonSprite::create("Save", "goldFont.fnt", "GJ_button_01.png", .8f),
			this,
			menu_selector(BilibiliSetupPopup::onSave)
		);
		saveButton->setID("save-button"_spr);
		m_buttonMenu->addChildAtPosition(saveButton, Anchor::Bottom, {-62.f, 30.f});

		auto clearButton = CCMenuItemSpriteExtra::create(
			ButtonSprite::create("Clear", "goldFont.fnt", "GJ_button_06.png", .8f),
			this,
			menu_selector(BilibiliSetupPopup::onClear)
		);
		clearButton->setID("clear-button"_spr);
		m_buttonMenu->addChildAtPosition(clearButton, Anchor::Bottom, {62.f, 30.f});

		return true;
	}

	void onSave(CCObject*) {
		auto uid = string::trim(m_input->getString());
		if (!isValidBilibiliUID(uid)) {
			Notification::create("Please enter a numeric Bilibili UID", NotificationIcon::Error)->show();
			return;
		}

		if (!this->upload(uid)) return;

		Mod::get()->setSavedValue<std::string>(SAVED_UID_KEY, uid);
		Notification::create("Bilibili UID saved", NotificationIcon::Success)->show();
		this->onClose(nullptr);
	}

	void onClear(CCObject*) {
		if (!this->upload("")) return;

		Mod::get()->setSavedValue<std::string>(SAVED_UID_KEY, "");
		Notification::create("Bilibili UID cleared", NotificationIcon::Success)->show();
		this->onClose(nullptr);
	}

	bool upload(std::string const& uid) {
		if (GJAccountManager::get()->m_accountID <= 0) {
			Notification::create("Log in to your Geometry Dash account first", NotificationIcon::Error)->show();
			return false;
		}

		user_data::upload(matjson::makeObject({{"uid", uid}}));
		return true;
	}

public:
	static BilibiliSetupPopup* create() {
		auto popup = new BilibiliSetupPopup();
		if (popup->init()) {
			popup->autorelease();
			return popup;
		}
		CC_SAFE_DELETE(popup);
		return nullptr;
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
	ButtonSettingPressedEventV3(Mod::get(), "set-bilibili-uid")
		.listen([](std::string_view buttonKey) {
			if (buttonKey == "open") {
				if (auto popup = BilibiliSetupPopup::create()) popup->show();
			}
		}).leak();

	ButtonSettingPressedEventV3(Mod::get(), "how-to-become-eternalluna")
		.listen([](std::string_view buttonKey) {
			if (buttonKey == "open") {
				if (auto popup = EternallunaPopup::create()) popup->show();
			}
		}).leak();
}
