#ifndef INCRUST_H
#define INCRUST_H

/*--------------------------------------------------------------------------*/
extern S32 InitIncrustDisp(S16 type, S16 num, S32 x, S32 y, S16 info, S16 move, S32 timeout);
/*--------------------------------------------------------------------------*/
extern void PosObjIncrust(T_INCRUST_DISP *ptrdisp, S32 num);
/*--------------------------------------------------------------------------*/
extern void ChangeIncrustPos(S32 xp0, S32 yp0, S32 xp1, S32 yp1);
/*--------------------------------------------------------------------------*/
extern void ClearIncrusts(S32 type);
/*--------------------------------------------------------------------------*/
/* window: the first row of the screen a dialogue's window takes, when the bubble
   is drawn into it as it opens; what lies there stays with the window. */
extern void DrawBulle(S32 numobj, S32 window = -1);
/*--------------------------------------------------------------------------*/
/* What play shows, with UiScale: in the canvas's pixels, until the scene is
   drawn again. DrawIncrustScaled is FALSE when the caller is to draw it. */
extern S32 IncrustCount(T_INCRUST_DISP *ptrdisp);
extern S32 DrawIncrustScaled(T_INCRUST_DISP *ptrdisp, S32 num);
extern void DrawHudText(S32 x, S32 y, const char *str, S32 colour, S32 shadow);
extern void DrawHudSprite(S32 x, S32 y, S32 sprite); // as PtrAffGraph takes it
extern void DrawHudGraph(S32 x, S32 y, S32 sprite);  // one of SPRITES.HQR
extern void DrawHudObject(S32 x0, S32 y0, S32 x1, S32 y1, S32 shade, S16 *ptr3do, S32 beta, S32 lfactor, S32 zoom);
/*--------------------------------------------------------------------------*/
/* GpuScene HUD hooks used by the AffScene incrust loop and DrawBulle. Both
   return TRUE when the quad landed in the FBO (Log's footprint punched);
   FALSE leaves the caller on Font / PtrAffGraph. */
extern S32 TryGpuIncrustText(S32 x, S32 y, const char *str);
extern S32 TryGpuIncrustSprite(S32 xp, S32 yp, S32 sprite);
/*--------------------------------------------------------------------------*/

#endif // INCRUST_H
