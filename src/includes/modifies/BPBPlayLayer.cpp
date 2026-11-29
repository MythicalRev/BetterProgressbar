#include <Geode/Geode.hpp>
#include <Geode/utils/base64.hpp>

using namespace geode::prelude;

#include <Geode/modify/PlayLayer.hpp>
class $modify(BPBPlayLayer, PlayLayer) {
    struct Fields {
        float m_highestPercent = 0.0f;
        float m_sessionBestPercent = 0.0f;
        std::string m_loadedSource;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        m_fields->m_highestPercent = level->m_normalPercent;

        return true;
    }

    geode::ByteVector loadImageToByteVector(const asp::fs::Path& imagePath) {
        auto res = geode::utils::file::readBinary(imagePath);
        if (!res) {
            geode::log::error("Failed to read {}: {}", imagePath.string(), res.unwrapErr());
            return {};
        }
        return std::move(res).unwrap();
    }

    void applyCustomTexture(geode::ByteVector const& data) {
        if (!m_progressBar || data.empty()) return;

        auto prog = static_cast<CCSprite*>(m_progressBar->getChildByID("prog"_spr));
        if (!prog) return;

        auto img = new CCImage();
        if (img->initWithImageData(const_cast<unsigned char*>(data.data()), data.size())) {
            auto tex = new CCTexture2D();
            if (tex->initWithImage(img)) {
                prog->setTexture(tex);
            }
            tex->release();
        }
        img->release();
    }

    void updateFill() {
        if (!m_progressBar) return;

        auto prog = static_cast<CCSprite*>(m_progressBar->getChildByID("prog"_spr));
        auto progSprite = static_cast<CCSprite*>(m_progressBar->getChildByIndex(0));
        if (!prog || !progSprite || !prog->getTexture()) return;

        prog->setColor({255, 255, 255});
        prog->setAnchorPoint({0, .5f});
        prog->setPosition(ccp(progSprite->getPositionX(), m_progressBar->getContentSize().height / 2));

        float barWidth = m_progressBar->getContentSize().width;
        float fillWidth = progSprite->getTextureRect().size.width * progSprite->getScaleX();
        float fillRatio = fillWidth / barWidth;

        auto texSize = prog->getTexture()->getContentSize();
        float displayHeight = progSprite->getTextureRect().size.height * progSprite->getScaleY();

        prog->setScaleX(barWidth / texSize.width);
        prog->setScaleY((displayHeight / texSize.height) * 0.65f);
        prog->setTextureRect(CCRect(0, 0, texSize.width * fillRatio, texSize.height));

        progSprite->setZOrder(-2);
        progSprite->setVisible(false);
        prog->setZOrder(-1);
        prog->setVisible(true);
    }

    void updateBar(float dt) {
        if (!m_progressBar) return;

        if (Mod::get()->getSavedValue<bool>("custom_bar", false)) {
            auto path = Mod::get()->getSettingValue<asp::fs::Path>("customBar");
            bool usePath = path != "Please pick an image file.";

            std::string key;
            std::string saved;
            if (usePath) {
                key = "path:" + path.string();
            } else {
                saved = Mod::get()->getSavedValue<std::string>("selected_bar", "");
                key = "saved:" + std::to_string(std::hash<std::string>{}(saved));
            }

            if (key != m_fields->m_loadedSource) {
                geode::ByteVector data;
                if (usePath) {
                    data = loadImageToByteVector(path);
                } else if (!saved.empty()) {
                    data = geode::utils::base64::decode(saved).unwrapOr(geode::ByteVector{});
                }

                if (!data.empty()) {
                    applyCustomTexture(data);
                } else {
                    geode::log::error("Custom bar image could not be loaded.");
                }
                m_fields->m_loadedSource = key;
            }

            updateFill();
        } else {
            auto prog = m_progressBar->getChildByID("prog"_spr);
            auto progSprite = m_progressBar->getChildByIndex(0);

            if (prog) prog->setVisible(false);
            if (progSprite) progSprite->setVisible(true);
        }

        auto sessionBest = m_progressBar->getChildByID("sessionbest"_spr);
        if (sessionBest) {
            bool show = Mod::get()->getSettingValue<bool>("sessionOn")
                && m_fields->m_sessionBestPercent > 1.0f
                && m_fields->m_sessionBestPercent != m_fields->m_highestPercent;
            sessionBest->setVisible(show);
        }

        auto bestPercent = m_progressBar->getChildByID("bestpercent"_spr);
        if (bestPercent) {
            bool show = Mod::get()->getSettingValue<bool>("bestOn")
                && m_fields->m_highestPercent > 1.0f
                && m_fields->m_highestPercent < 100.0f;
            bestPercent->setVisible(show);
        }
    }

    void startGame() {
        PlayLayer::startGame();

        if (this->m_progressBar) {
            this->scheduleOnce(schedule_selector(BPBPlayLayer::setupProgressIndecators), 0.0f);
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);

        auto deathPercent = this->getCurrentPercent();

        if (deathPercent > 0.1f) {
            if (deathPercent > m_fields->m_highestPercent) {
                m_fields->m_highestPercent = deathPercent;
            }

            if (deathPercent > m_fields->m_sessionBestPercent) {
                m_fields->m_sessionBestPercent = deathPercent;
            }

            changeProgressIdecators();
        }
    }

    void setupProgressIndecators(float) {
        auto progressBar = this->m_progressBar;
        if (!progressBar) return;
        if (progressBar->getChildByID("prog"_spr)) return;

        auto progSprite = static_cast<CCSprite*>(progressBar->getChildByIndex(0));
        if (!progSprite) return;

        auto newSprite = CCSprite::create();
        newSprite->setColor({255, 255, 255});
        newSprite->setAnchorPoint({0, .5f});
        newSprite->setPosition(ccp(progSprite->getPositionX(), progressBar->getContentSize().height / 2));
        newSprite->setScale(progSprite->getScale());
        newSprite->setZOrder(-1);
        newSprite->setTextureRect(progSprite->getTextureRect());
        newSprite->setID("prog"_spr);

        progressBar->addChild(newSprite);

        this->schedule(schedule_selector(BPBPlayLayer::updateBar));

        auto sessionBest = CCSprite::create("sessionBest.png"_spr);
        if (sessionBest) {
            sessionBest->setPositionX(0.0f);
            sessionBest->setPositionY(8.0f);
            sessionBest->setScale(0.15f);
            sessionBest->setID("sessionbest"_spr);
            sessionBest->setVisible(false);
            progressBar->addChild(sessionBest);
        }

        auto bestPercent = CCSprite::create("best.png"_spr);
        if (bestPercent) {
            bestPercent->setPositionX((progressBar->getContentSize().width * m_fields->m_highestPercent) / 100.0f);
            bestPercent->setPositionY(8.0f);
            bestPercent->setScale(0.17f);
            bestPercent->setID("bestpercent"_spr);
            progressBar->addChild(bestPercent);
        }

        changeProgressIdecators();
    }

    void changeProgressIdecators() {
        auto progressBar = this->m_progressBar;

        if (progressBar && !this->m_isPracticeMode) {
            auto bestPercent = progressBar->getChildByID("bestpercent"_spr);
            auto sessionBest = progressBar->getChildByID("sessionbest"_spr);

            if (bestPercent) {
                if (m_fields->m_highestPercent > 1.0f) {
                    bestPercent->setVisible(true);
                    bestPercent->setPositionX((progressBar->getContentSize().width * m_fields->m_highestPercent) / 100.0f);
                } else {
                    bestPercent->setVisible(false);
                }
            }

            if (sessionBest && m_fields->m_sessionBestPercent > 1.0f) {
                sessionBest->setVisible(true);
                sessionBest->setPositionX((progressBar->getContentSize().width * m_fields->m_sessionBestPercent) / 100.0f);
            }

            if (sessionBest && bestPercent && m_fields->m_sessionBestPercent == m_fields->m_highestPercent) {
                sessionBest->setVisible(false);
                sessionBest->setPositionX((progressBar->getContentSize().width * m_fields->m_sessionBestPercent) / 100.0f);
            }

            if (bestPercent && (m_fields->m_highestPercent < 1.0f || m_fields->m_highestPercent >= 100.0f)) {
                bestPercent->setVisible(false);
            }
        }
    }
};