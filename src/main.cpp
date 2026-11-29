#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

#include "includes/custom/CustomBarPopup.hpp"
#include "includes/modifies/BPBPlayLayer.cpp"

using namespace geode::prelude;

geode::ByteVector loadImageToByteVector(const asp::fs::Path& imagePath) {
    auto res = geode::utils::file::readBinary(imagePath);
    if (!res) {
        geode::log::error("Failed to read {}: {}", imagePath.string(), res.unwrapErr());
        return {};
    }
    return std::move(res).unwrap();
}

$on_mod(Loaded) {
    listenForSettingChanges<asp::fs::Path>("customBar", [](asp::fs::Path value) {
        if (Mod::get()->getSettingValue<asp::fs::Path>("customBar") != "Please pick an image file.") {
            auto data = loadImageToByteVector(Mod::get()->getSettingValue<asp::fs::Path>("customBar"));

            Loader::get()->queueInMainThread([data]() {
                auto img = new CCImage();
                if (img->initWithImageData(const_cast<unsigned char*>(data.data()), data.size())) {
                    auto tex = new CCTexture2D();
                    if (tex->initWithImage(img)) {

                        if (tex->getPixelsHigh() <= 1000 && tex->getPixelsWide() <= 1000) {
                            Mod::get()->setSavedValue<bool>("custom_bar", true);
                        } else {
                            geode::Notification::create("Image Too Large! (Max 1000x1000)", geode::NotificationIcon::Error, 5.0f)->show();
                            Mod::get()->setSettingValue<asp::fs::Path>("customBar", "Please pick an image file.");
                        }

                        tex->release();
                        img->release();
                    }
                }
                img->release();
            });
        }
    });
}

#include <Geode/modify/PauseLayer.hpp>
class $modify(BPBPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto spr = CircleButtonSprite::createWithSprite("buttonicon.png"_spr, 1.f, CircleBaseColor::Green, CircleBaseSize::Tiny);

        spr->setScale(1.2f);

        auto openBars = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(BPBPauseLayer::onButton)
        );

        auto menu = this->m_mainLayer->getChildByID("right-button-menu");
        menu->addChild(openBars);
        openBars->setID("openBars"_spr);
        menu->updateLayout();
    }

    void onButton(CCObject*) {
        CustomBarPopup::create()->show();
    }
};