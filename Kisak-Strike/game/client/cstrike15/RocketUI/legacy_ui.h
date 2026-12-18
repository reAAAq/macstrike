#pragma once

#include <rocketui/rocketui.h>

namespace LegacyUI
{
    int Mode();
    bool Enabled();
    float Size();
    bool Equipment( const char *weapon, char *path, int size );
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
        bool Sync( const char *name, bool visible, bool requireModel = true );
        void Close();
        Rml::ElementDocument *document = nullptr;

    private:
        bool enabled = false;
        bool shown = false;
        float size = 0;
    };
}
