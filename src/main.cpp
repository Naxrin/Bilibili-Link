#include <Geode/Geode.hpp>
#include <regex>

using namespace geode::prelude;

#include <Geode/modify/ProfilePage.hpp>
class $modify(MyProfilePage, ProfilePage) {
	struct Fields {
		int status = -1; // -1 
	};

	void loadPageFromUserInfo(GJUserScore* score) {
		log::info("load page from user info start custom = {}", score->m_customString);
		ProfilePage::loadPageFromUserInfo(score);
		this->checkBilibiliButton();
		log::info("load page from user info finish custom = {}", score->m_customString);

	}
	void checkBilibiliButton() {
		// he should have a socials menu first
		auto socialsMenu = this->m_mainLayer->getChildByID("socials-menu");
		if (!socialsMenu) return;

		auto biliBtn = socialsMenu->getChildByID("bilibili-button"_spr);

		log::info("log m_score: {}", m_score ? "yes" : "no");

		// existance and regex
		if (m_fields->status == -1) {
			if (!this->m_score || this->m_score->m_customString == "")
				m_fields->status = 0;
			else {
				std::regex pt(R"w(^\d+$)w");
				std::smatch match;
				m_fields->status = std::regex_match(this->m_score->m_customString, match, pt);
			}
		}

		// if he should add...
		if (!biliBtn && this->m_score && m_fields->status) {
			auto spr = CCSprite::create("bilibili.png"_spr);
			auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(MyProfilePage::onSocialPage));
			btn->setTag(114514);
			btn->setID("bilibili-button"_spr);
			socialsMenu->addChild(btn);
			btn->setOrderOfArrival(-810);
			socialsMenu->updateLayout();
		}		

		// if he should remove...
		else if (biliBtn && !m_fields->status) {
			biliBtn->removeFromParentAndCleanup(true);
			socialsMenu->updateLayout();
		}


		
	}

	void onSocialPage(CCObject* sender) {
		if (sender->getTag() == 114514)
			CCApplication::sharedApplication()->openURL(fmt::format("https://space.bilibili.com/{}", this->m_score->m_customString).c_str());
			//CCApplication::sharedApplication()->openURL(fmt::format("https://www.youtube.com/channel/{}", this->m_score->m_youtubeURL).c_str());
		else
		 	ProfilePage::onSocialPage(sender);
	}
};