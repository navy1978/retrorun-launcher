#pragma once
#include <SDL.h>
#include <algorithm>
#include <array>

// Custodia di plastica lucida attorno alla copertina, come una scatola Mega Drive.
//
// Solo primitive SDL2 (SDL_RenderFillRects e SDL_RenderDrawRect), nessuna
// texture nuova, nessun pixel letto o scritto. Costo per frame: un numero
// fisso di rettangoli, deciso dal numero di righe (una per 2 px di altezza).
//
// Struttura, dall'esterno verso l'interno:
//  1. ombra esterna morbida sotto e a destra della custodia;
//  2. bordo della scatola in plastica: cornice chiara in alto/sinistra e scura
//     in basso/destra, spessa una frazione della copertina;
//  3. vetro: riflesso diagonale ampio che copre tutta la copertina, piu' tenue
//     di prima e senza bordi netti, con la luce che viene dall'alto a sinistra;
//  4. riflesso speculare nell'angolo in alto a sinistra, il "lustro" vero.
//
// Il gradiente e' fatto con molti passi di alpha bassi: a 640x480 differenze
// di 1-2 di alpha sono invisibili come scalini ma danno una sfumatura continua.
class CoverGloss {
public:
    // Va chiamato una volta per copertina, dopo aver disegnato l'artwork.
    // picture e' il rettangolo effettivo della copertina.
    static void draw(SDL_Renderer* renderer,const SDL_Rect& picture) {
        if(picture.w<=0 || picture.h<=0) return;

        SDL_Rect previous{},clip=picture;
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        SDL_RenderGetClipRect(renderer,&previous);
        if(clipped && !SDL_IntersectRect(&picture,&previous,&clip)) return;

        SDL_BlendMode mode;SDL_GetRenderDrawBlendMode(renderer,&mode);
        Uint8 r=0,g=0,b=0,a=0;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);

        SDL_RenderSetClipRect(renderer,&clip);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);

        // Batch strips of the same color: preserve blending order without
        // issuing hundreds of tiny SDL calls for each cover on RK3326.
        std::array<SDL_Rect,128> batch{};int used=0;
        const auto flush=[&]{if(used){SDL_RenderFillRects(renderer,batch.data(),used);used=0;}};
        const auto strip=[&](SDL_Rect box){batch[used++]=box;if(used==int(batch.size()))flush();};

        // Una riga ogni 2 px: sfumatura continua, meta' dei fill.
        const int rows=std::max(1,picture.h/2);
        const int rowHeight=std::max(1,(picture.h+rows-1)/rows);

        // --- 1. vetro: riflesso diagonale ampio ------------------------------
        // Una banda larga ~70% della copertina, inclinata, che attraversa tutto
        // il lato in alto a sinistra. Alpha bassissima (max 9) e bordi sfumati
        // in piu' passi: deve sembrare luce riflessa, non una striscia.
        {
            const int slope=rowHeight*70/100;          // ~35 gradi
            const int base=picture.w*12/100;
            const int bandWidth=picture.w*70/100;
            const int steps=8;
            for(int step=0;step<steps;++step) {
                const float t=(step+1.f)/(steps+1.f);
                // alpha cresce verso il centro della banda, poi si chiude
                const Uint8 alpha=static_cast<Uint8>(std::max(1.f,9.f*t));
                const int inset=static_cast<int>(bandWidth*0.5f*(1.f-t));
                SDL_SetRenderDrawColor(renderer,255,255,255,alpha);
                for(int row=0;row<rows;++row) {
                    const int y=picture.y+row*rowHeight;
                    const int x=picture.x+base+row*slope+inset;
                    const int w=std::max(1,bandWidth-2*inset);
                    const SDL_Rect box{x,y,w,std::min(rowHeight,picture.y+picture.h-y)};
                    if(box.h<=0) break;
                    strip(box);
                }
                flush();
            }
        }

        // --- 2. lustro nell'angolo in alto a sinistra ------------------------
        // Triangolo chiaro sfumato: la luce che "sfonda" la plastica.
        {
            const int size=std::max(6,std::min(picture.w,picture.h)/3);
            const int steps=6;
            for(int step=0;step<steps;++step) {
                const float t=(step+1.f)/(steps+1.f);
                const Uint8 alpha=static_cast<Uint8>(std::max(1.f,22.f*(1.f-t)));
                const int inset=static_cast<int>(size*(1.f-t));
                SDL_SetRenderDrawColor(renderer,255,255,255,alpha);
                for(int row=inset;row<size;++row) {
                    const int y=picture.y+row;
                    if(y>=picture.y+picture.h) break;
                    const int w=std::max(1,size-row);
                    const SDL_Rect box{picture.x+inset,y,w,1};
                    strip(box);
                }
                flush();
            }
        }

        // --- 3. bordo della scatola in plastica ------------------------------
        // Cornice spessa: chiara in alto e a sinistra, scura in basso e a destra.
        // E' quello che da' l'idea della custodia, piu' del riflesso.
        const int frame=std::max(2,picture.w/28);
        // esterno: bordo scuro sottile tutto intorno (lo spessore della plastica)
        SDL_SetRenderDrawColor(renderer,20,20,24,150);
        const SDL_Rect outer{picture.x,picture.y,picture.w,frame/2};
        SDL_RenderFillRect(renderer,&outer);
        const SDL_Rect outerL{picture.x,picture.y,frame/2,picture.h};
        SDL_RenderFillRect(renderer,&outerL);
        // interno chiaro in alto e a sinistra, sfumato in due passi
        SDL_SetRenderDrawColor(renderer,255,255,255,60);
        const SDL_Rect innerT{picture.x,picture.y+frame/2,picture.w,frame/2};
        SDL_RenderFillRect(renderer,&innerT);
        const SDL_Rect innerL{picture.x+frame/2,picture.y,frame/2,picture.h};
        SDL_RenderFillRect(renderer,&innerL);
        SDL_SetRenderDrawColor(renderer,255,255,255,28);
        const SDL_Rect innerT2{picture.x,picture.y+frame,picture.w,frame/2};
        SDL_RenderFillRect(renderer,&innerT2);
        // ombra interna in basso e a destra
        SDL_SetRenderDrawColor(renderer,0,0,0,90);
        const SDL_Rect bot{picture.x,picture.y+picture.h-frame,picture.w,frame};
        SDL_RenderFillRect(renderer,&bot);
        const SDL_Rect right{picture.x+picture.w-frame,picture.y,frame,picture.h};
        SDL_RenderFillRect(renderer,&right);

        SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
        SDL_SetRenderDrawColor(renderer,r,g,b,a);
        SDL_SetRenderDrawBlendMode(renderer,mode);
    }
};
