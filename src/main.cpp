#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include <Geode/modify/ProfilePage.hpp>
class $modify(MyProfilePage, ProfilePage) {
	void updateUserScoreFinished() override {
		ProfilePage::updateUserScoreFinished();
		//log::info("update user score");
		this->checkBilibiliButton();
	}

	void onUpdate(CCObject* sender) {
		ProfilePage::onUpdate(sender);
		//log::info("update");
		this->checkBilibiliButton();
	}

	bool init(int id, bool own) {
		//log::info("init");	
		if (!ProfilePage::init(id, own)) return false;
		this->checkBilibiliButton();
		return true;
	}

	void checkBilibiliButton() {
		// he should have a socials menu first
		auto socialsMenu = this->m_mainLayer->getChildByID("socials-menu");
		if (!socialsMenu) return;

		auto biliBtn = socialsMenu->getChildByID("bilibili-button"_spr);

		// if he should add...
		if (!biliBtn && (!this->m_score || (this->m_score && this->m_score->m_customString != ""))) {
			auto spr = CCSprite::createWithSpriteFrameName("gj_ytIcon_001.png");
			auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(MyProfilePage::onSocialPage));
			btn->setTag(114514);
			btn->setID("bilibili-button"_spr);
			socialsMenu->addChild(btn);
			btn->setOrderOfArrival(-810);
			socialsMenu->updateLayout();			
		}		

		// if he should remove...
		else if (biliBtn && this->m_score && this->m_score->m_customString == "") {
			biliBtn->removeFromParentAndCleanup(true);
			socialsMenu->updateLayout();
			return;
		}


		
	}

	void onSocialPage(CCObject* sender) {
		if (sender->getTag() == 114514)
			CCApplication::sharedApplication()->openURL(fmt::format("https://space.bilibili.com/{}", this->m_score->m_customString).c_str());
		else
		 	ProfilePage::onSocialPage(sender);
	}
};