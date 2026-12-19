#pragma once

namespace SourcePanorama
{
    enum Page { None, Home, Teams, Buy, Loading, PauseMenu };
#ifdef __APPLE__
    struct Player { int id, team; bool bot; char name[128]; };
    struct Item
    {
        int category, price;
        char gun[64], title[128];
        int clip, reserve, damage, reward, rewardPercent;
        float cycleTime, armorRatio;
    };
    struct SettingRange { const char *name; float low, high; };
    constexpr int NumVideoOptions = 11;
    extern const SettingRange videoOptions[NumVideoOptions];
    struct Setting { const char *name; float value, defaultValue; };
    struct KeyBinding { const char *action; char key[32], joystick[32]; };
    struct Roster
    {
        int local, team, count;
        Player players[128];
    };
    void ReadRoster( Roster &roster );
    struct State : Roster
    {
        Page page;
        const unsigned char *backbuffer;
        int itemCount, seconds, cash;
        char language[64], map[128], game[1024], background[64];
        int gameType, gameMode, roundTime, fragLimit, maxRounds;
        char autobuy[32], rebuy[32], cancel[32], donate[32];
        int width, height, displayMode, samples, vsync, filtering;
        int shadows, textureDetail, effects, shaders, queueMode;
        bool tv, motionBlur, fxaa;
        bool noNumberBuy, centerBuyWheel;
        int numSettings;
        Setting settings[80];
        int numVideo;
        Setting video[NumVideoOptions];
        Item items[64];
    };
    struct Action
    {
        Page page;
        char type[32], value[128];
        int gameType, gameMode, difficulty;
        float number;
        bool edited[NumVideoOptions];
        float video[NumVideoOptions];
    };
    bool Enabled();
    bool BuyItemsDirty();
    void BuyState( State &state );
    void ReadWeaponStats( State &state );
    bool DonationHeld( int key );
    void BuyAction( const char *gun );
    bool Show( Page page, const char *level = nullptr );
    void Progress( float fraction, bool ready );
    void Hide( Page page );
    void Frame();
    bool Present( const State &state );
    void Dismiss( Page page );
    Page Current();
    void UpdateSettings( const State &state, int revision );
    void UpdateBindings( const KeyBinding *keys, int count );
    void Update( int seconds, int cash );
    bool Poll( Action &action );
    void Snapshot( const char *directory );
    bool Key( Page page, const char *key, bool activate = false );
#else
    inline bool Show( Page, const char * = nullptr ) { return false; }
    inline void Hide( Page ) {}
#endif
}
