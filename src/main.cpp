#include <Geode/Geode.hpp>
#include <Geode/modify/MyStuffPopup.hpp>

#define USER_DATA_API_EVENTS
#include <hiimjasmine00.user_data_api/Events.hpp>
#include <hiimjasmine00.user_data_api/UserDataAPI.hpp>

#include <asp/time/Duration.hpp>
#include <arc/time/Sleep.hpp>

using namespace geode::prelude;

namespace {
	// index as order, content as id name
	constexpr std::array<std::string_view, 5> SOCIAL_BUTTON_IDS = {
		"youtube-button",
		"twitter-button",
		"twitch-button",
		"instagram-button",
		"tiktok-button",
	};

	constexpr std::string_view SAVED_UID_KEY = "bilibili-uid";

	// arbitrary tag to locathe btn
	constexpr int BILIBILI_BUTTON_TAG = 114514;

	// empty means clear
	bool isValid(std::string_view uid) {
		return uid.size() <= 20 && std::ranges::all_of(uid, [](char c) {
			return c >= '0' && c <= '9';
		});
	}

	// A GD account is required to upload data.
	bool isLoggedIn() {
		auto account = GJAccountManager::get();
		return account && account->m_accountID > 0;
	}

	void showLoginRequired() {
		FLAlertLayer::create("Nope!", "Login to a GD account first!", "OK")->show();
	}

	// parse and check from json with max tolerance
	std::optional<std::string> uidFromJson(matjson::Value const& json) {
		if (json.isString()) {
			if (auto uid = json.asString(); uid.isOk()) {
				std::string value = std::move(uid).unwrap();
				if (isValid(value)) return value;
			}
			return std::nullopt;
		}

		if (json.isObject()) {
			auto const& id = json["bilibili-uid"];
			if (id.isString()) {
				if (auto uid = id.asString(); uid.isOk()) {
					std::string value = std::move(uid).unwrap();
					if (isValid(value)) return value;
				}
			}
			else if (id.isNumber()) {
				if (auto uid = id.asUInt(); uid.isOk()) {
					std::string value = fmt::format("{}", uid.unwrap());
					if (isValid(value)) return value;
				}
			}
		}

		return std::nullopt;
	}

	// returns nonsense for null account
	std::optional<std::string> getUID(GJUserScore* score) {
		auto data = user_data::get<matjson::Value>(score);
		if (data.isErr()) return std::nullopt;
		return uidFromJson(data.unwrap());
	}

	// is it worthy to retry?
	constexpr int UPLOAD_VERIFY_ATTEMPTS = 3;
	constexpr auto UPLOAD_VERIFY_DELAY = asp::Duration::fromMillis(1000);

	void verifyUpload(
		std::string uid, int accountID, int attempt, geode::Function<void()> onResult = nullptr
	) {
		auto url = fmt::format(
			"https://userdataapi.dankmeme.dev/v1/data?players={}&mods={}",
			accountID, GEODE_MOD_ID
		);

		geode::async::spawn(arc::sleepFor(UPLOAD_VERIFY_DELAY), [
			url = std::move(url), uid = std::move(uid), accountID, attempt,
			onResult = std::move(onResult)
		]() mutable {
			geode::async::spawn(web::WebRequest().get(url), [
				uid = std::move(uid), accountID, attempt, onResult = std::move(onResult)
			](web::WebResponse res) mutable {
				bool matches = false;
				if (res.ok()) {
					auto json = res.json();
					if (json.isOk()) {
						auto data = json.unwrap();
						auto const& account = data[fmt::to_string(accountID)];
						auto const& mod = account[GEODE_MOD_ID];
						auto const& value = mod["bilibili-uid"];

						std::string stored;
						if (value.isString()) {
							stored = value.asString().unwrapOr("");
						}
						else if (value.isNumber()) {
							stored = fmt::format("{}", value.asUInt().unwrapOr(0));
						}
						matches = stored == uid;
					}
				}

				if (matches) {
					Mod::get()->setSavedValue<std::string>(SAVED_UID_KEY, uid);
					Notification::create(
						uid.empty() ? "Bilibili UID cleared" : "Bilibili UID saved",
						NotificationIcon::Success
					)->show();
					if (onResult) onResult();
				}
				else if (attempt + 1 < UPLOAD_VERIFY_ATTEMPTS) {
					verifyUpload(std::move(uid), accountID, attempt + 1, std::move(onResult));
				}
				else {
					Notification::create(
						"This input is OK but upload failed!",
						NotificationIcon::Error
					)->show();
					if (onResult) onResult();
				}
			});
		});
	}
}

class $modify(BilibiliStuffPopup, MyStuffPopup) {
	bool init(GJUserScore* score) {
		if (!this->MyStuffPopup::init(score)) return false;

		if (!score) return true;

		// If the profile data is already available, add the button now.
		this->tryAddBilibiliButton(score);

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
		if (!score)
			return;
		std::optional<std::string> uid = getUID(score);
		if (uid) {
			this->addBilibiliButton(*uid);
		}
	}

	// why not go to another menu, Mr. Close Button?
	void alignSocialButtons() {
		if (!this->m_buttonMenu) return;

		auto items = CCArray::create();

		// The close button uses tag -1, so tag 0 belongs to YouTube.
		for (std::size_t tag = 0; tag < SOCIAL_BUTTON_IDS.size(); ++tag) {
			auto button = typeinfo_cast<CCMenuItemSpriteExtra*>(
				this->m_buttonMenu->getChildByTag(static_cast<int>(tag))
			);
			if (!button) continue;

			if (button->getID().empty()) {
				button->setID(std::string(SOCIAL_BUTTON_IDS[tag]));
			}

			items->addObject(button);
		}

		// Bilibili goes last, on the right.
		if (auto bilibiliButton = typeinfo_cast<CCMenuItemSpriteExtra*>(
				this->m_buttonMenu->getChildByTag(BILIBILI_BUTTON_TAG))) {
			items->addObject(bilibiliButton);
		}

		// same position the game uses for its social row
		auto winSize = CCDirector::get()->getWinSize();
		auto position = this->m_buttonMenu->convertToNodeSpace({
			winSize.width / 2.f,
			winSize.height / 2.f - 10.f,
		});
		GameToolbox::alignItemsHorisontally(items, 9.f, position, false);
	}

	// add a button
	void addBilibiliButton(std::string const& uid) {
		if (!isValid(uid) || !this->m_buttonMenu)
			return;

		if (auto btn = typeinfo_cast<CCMenuItemSpriteExtra*>(
				this->m_buttonMenu->getChildByTag(BILIBILI_BUTTON_TAG))) {
			// the download may finish after the popup was already built.
			btn->setUserObject("bilibili-uid"_spr, CCString::create(uid));
			this->alignSocialButtons();
			return;
		}

		auto sprite = CCSprite::create("bilibili.png"_spr);
		if (!sprite) return;

		// Match the size of the game's social icons.
		auto size = sprite->getContentSize();
		sprite->setScale(32.f / std::max(size.width, size.height));

		auto button = CCMenuItemSpriteExtra::create(
			sprite, this, menu_selector(BilibiliStuffPopup::onBilibili)
		);
		button->setID("bilibili-button"_spr);
		button->setTag(BILIBILI_BUTTON_TAG);
		button->setSizeMult(1.2f);
		button->setUserObject("bilibili-uid"_spr, CCString::create(uid));
		this->m_buttonMenu->addChild(button);

		this->alignSocialButtons();
	}

	// Opens the Bilibili space of the UID stored on the clicked button.
	void onBilibili(CCObject* sender) {
		auto button = typeinfo_cast<CCMenuItemSpriteExtra*>(sender);
		CCString* uid = button ? typeinfo_cast<CCString*>(button->getUserObject("bilibili-uid"_spr)) : nullptr;
		if (!uid || !isValid(uid->getCString())) return;

		CCApplication::sharedApplication()->openURL(
			fmt::format("https://space.bilibili.com/{}", uid->getCString()).c_str()
		);
	}
};

class BilibiliSetupPopup : public geode::Popup {
protected:
	// numeric only, max 20 characters
	TextInput* m_input = nullptr;
	CCMenuItemSpriteExtra* m_saveButton = nullptr;
	LoadingSpinner* m_spinner = nullptr;
	bool m_uploading = false;

	bool init() {
		if (!this->Popup::init(380.f, 160.f))
			return false;

		this->setTitle("Bind your Bilibili UID", "goldFont.fnt", .7f);
		this->setID("bilibili-setup-popup"_spr);

		auto info = CCLabelBMFont::create("Enter your Bilibili UID binding with", "bigFont.fnt");
		info->setScale(0.55f);
		this->m_mainLayer->addChildAtPosition(info, Anchor::Top, {0.f, -43.f});

		auto name = CCLabelBMFont::create(
			//fmt::format("GD account: {}", GameManager::get()->m_playerName).c_str(), "bigFont.fnt"
			"your in-game account", "bigFont.fnt"
		);
		name->setScale(0.55f);
		this->m_mainLayer->addChildAtPosition(name, Anchor::Top, {0.f, -70.f});

		this->m_input = TextInput::create(240.f, "Bilibili UID", "bigFont.fnt");
		this->m_input->setCommonFilter(CommonFilter::Uint);
		this->m_input->setNumericMode(true);
		this->m_input->setMaxCharCount(20);
		this->m_input->setString(Mod::get()->getSavedValue<std::string>(SAVED_UID_KEY, ""));
		this->m_input->setEnterCallback([this](std::string const&) {
			this->onConfirm(nullptr);
		});
		this->m_mainLayer->addChildAtPosition(this->m_input, Anchor::Center, {0.f, -20.f});

		this->m_saveButton = CCMenuItemSpriteExtra::create(
			ButtonSprite::create("Confirm", "goldFont.fnt", "GJ_button_01.png", .8f),
			this,
			menu_selector(BilibiliSetupPopup::onConfirm)
		);
		this->m_saveButton->setID("save-button");
		this->m_buttonMenu->addChildAtPosition(this->m_saveButton, Anchor::Center, {0.f, -55.f});

		return true;
	}

	// While an upload is pending, swap the controls for a loading circle.
	void setUploading(bool uploading) {
		this->m_uploading = uploading;

		if (this->m_spinner) {
			this->m_spinner->removeFromParent();
			this->m_spinner = nullptr;
		}

		if (this->m_input) this->m_input->setVisible(!uploading);
		if (this->m_saveButton) this->m_saveButton->setVisible(!uploading);

		if (uploading) {
			this->m_spinner = LoadingSpinner::create(45.f);
			this->m_mainLayer->addChildAtPosition(this->m_spinner, Anchor::Center, {0.f, -40.f});
		}
	}

	// validate and upload
	void onConfirm(CCObject*) {
		if (this->m_uploading) return;

		std::string uid = geode::utils::string::trim(this->m_input->getString());

		// invalid input
		if (!isValid(uid)) {
			Notification::create("Please enter a numeric Bilibili UID", NotificationIcon::Error)->show();
			return;
		}

		if (!isLoggedIn()) {
			showLoginRequired();
			return;
		}

		int accountID = GJAccountManager::get()->m_accountID;

		// Keep the popup open (with a loading circle) until the server has
		// confirmed the uploaded value, then close it together with the result
		// notification.
		this->setUploading(true);

		user_data::upload(matjson::makeObject({{"bilibili-uid", uid}}));

		auto self = WeakRef<BilibiliSetupPopup>(this);
		verifyUpload(std::move(uid), accountID, 0, [self]() {
			if (auto popup = self.lock()) {
				popup->onClose(nullptr);
			}
		});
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

// hai zi wang popup
class EternallunaPopup : public geode::Popup {
protected:
	// page = 0-3
	int m_page = 0;
	// current image
	cocos2d::CCSprite* m_image = nullptr;
	geode::Button* m_prevBtn = nullptr;
	geode::Button* m_nextBtn = nullptr;

	// ppt page loader
	static std::string getPageSprite(int page) {
		return Mod::get()->expandSpriteName(fmt::format("ppt-{}.png", page + 1));
	}

	// edge
	void setArrowEnabled(geode::Button* button, bool enabled) {
		button->setEnabled(enabled);
		if (auto node = typeinfo_cast<cocos2d::CCNodeRGBA*>(button->getDisplayNode())) {
			node->setOpacity(enabled ? 255 : 90);
		}
	}

	// Replaces the current page image and updates the arrow states.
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

		this->m_mainLayer->addChildAtPosition(this->m_prevBtn, Anchor::Center, ccp(-227.f, 2.f));
		this->m_mainLayer->addChildAtPosition(this->m_nextBtn, Anchor::Center, ccp(227.f, 2.f));

		auto okButton = Button::createWithNode(
			ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", .8f),
			[this](Button*) { this->onClose(nullptr); }
		);
		this->m_mainLayer->addChildAtPosition(okButton, Anchor::Bottom, ccp(0.f, 10.f));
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
				if (!isLoggedIn()) {
					showLoginRequired();
					return;
				}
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
