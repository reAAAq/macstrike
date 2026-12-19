#ifndef KISAKSTRIKE_RKHUD_INFOBAR_H
#define KISAKSTRIKE_RKHUD_INFOBAR_H

#include <rocketui/rocketui.h>
#include "hudelement.h"

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core/DataModel.h"

extern ConVar cl_drawhud;

class RkHudInfoBar : public CHudElement {
public:
    explicit RkHudInfoBar(const char *value);
    ~RkHudInfoBar() noexcept override;

    // Overrides from CHudElement
    void LevelInit(void);
    virtual void LevelShutdown(void);
    virtual void SetActive(bool bActive);
    virtual bool ShouldDraw(void);
    void ShowPanel(bool bShow, bool force);

    void UnloadPanels();
    bool MsgFunc_AdjustMoney( const CCSUsrMsg_AdjustMoney &msg );
    CUserMessageBinder m_UMCMsgAdjustMoney;

    Rml::ElementDocument *m_pInstance;
    bool		m_bVisible;
    Rml::DataModelHandle m_dataModel;

private:
    void SyncPanels( bool visible );
    Rml::ElementDocument *m_healthPanel = nullptr;
    Rml::ElementDocument *m_weaponPanel = nullptr;
    int m_requestedPanels = 0;
    float m_panelSize = 0;
    int m_lastPlayer = -1;
    int m_lastWeapon = -1;
    int m_nextShell = 0;
    float m_damageUntil = 0;

};


#endif //KISAKSTRIKE_RKHUD_INFOBAR_H