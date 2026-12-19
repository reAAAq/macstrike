#pragma once

#include <rocketui/rocketui.h>
#include <string>

namespace LegacyUI
{
    std::string Localized( const char *token, const char *fallback );
    int Mode();
    bool Enabled();
    bool MatchEnded();
    float Size();
    bool SyncSafeZone();
    bool Equipment( const char *weapon, char *path, int size );
    Rml::ElementDocument *Menu( RocketDesinationContext_t context, const char *name, const char *fallback,
                                LoadDocumentFn load, UnloadDocumentFn unload );
    void LevelArtwork( Rml::ElementDocument *doc );
    bool HasAssets( const char *name );
    Rml::ElementDocument *LoadPanel( const char *name, bool requireModel = true );
    void ClosePanel( Rml::ElementDocument *&panel );
    void SetSize( Rml::ElementDocument *panel, float size );
    void Show( Rml::ElementDocument *panel, bool visible );

    // The owner supplies the data model and closes the overlay before removing it.
    // Failed loads are retried only on the next mode change or document reload.
    class Overlay
    {
    public:
        bool Sync( const char *name, bool visible, bool requireModel = true, float panelSize = 0 );
        void Close();
        Rml::ElementDocument *document = nullptr;

    private:
        bool enabled = false;
        bool shown = false;
        float size = 0;
    };
}
