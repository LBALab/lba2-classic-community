#ifndef MAPTOOLS_H
#define MAPTOOLS_H

/*--------------------------------------------------------------------------*/
extern S32 CalculAltitudeObjet(S32 x, S32 z, S32 cj);

/*--------------------------------------------------------------------------*/
extern S32 GiveTriangle(S32 x, S32 z);

/*--------------------------------------------------------------------------*/
extern S32 GiveTerrainCol(S32 x, S32 z);

/*--------------------------------------------------------------------------*/
extern U8 GiveTerrainCodeJeu(S32 x, S32 y, S32 z);

/*--------------------------------------------------------------------------*/
/* While set, SearchCameraPos looks past scenery and minds the ground and the
 * scene's objects alone (cam_see_past, NEARSCENERY.H). */
extern S32 SearchPastDecors;

extern S32 SearchCameraPos(S32 x, S32 y, S32 z, S32 objbeta, S32 mode);

/*--------------------------------------------------------------------------*/

#endif // MAPTOOLS_H
