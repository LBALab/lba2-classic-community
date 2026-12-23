#include "C_EXTERN.H"
#include "DIRECTORIES.H"
#include "FOLLOWCAM.H" /* FollowCamIsoPan: the brick lattice's sub-tile shift (Map2Screen below) */

#include <3D/CAMERA.H> /* IsoScale, ISO_PX: the interior view's scale (ISOVIEW.H) */
#include <3D/PROJREC.H>
#include <GPU/GPURENDERER.H> // GpuRenderer_SetBrickBank / DrawBrick / IsoWorldZO
#include <SVGA/SCREEN.H>
#include <SYSTEM/HQR.H>
#include <SYSTEM/LE.H>

/*══════════════════════════════════════════════════════════════════════════*
		      █▀▀▀▀ █▀▀▀█  █    █     █     █▀▀▀▀
		      ██ ▀█ ██▀█▀  ██   ██    ██    ██▀▀
		      ▀▀▀▀▀ ▀▀  ▀  ▀▀   ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

#define HEADER_BLOCK 3

#define DXBLOCK 0
#define DYBLOCK 1
#define DZBLOCK 2

extern S32 XS0, YS0, XS1, YS1, XS2, YS2, XS3, YS3; // bezier.c

/*-------------------------------------------------------------------------*/

S32 XpOrgw;
S32 YpOrgw;

#define NB_COLON 256 // 28
// Bricks per column (originally 150). Column 0 holds two diagonals, the
// bricks from XScreen -47 to -1: at 1920x1080 cube 11 puts 201 there.
#define MAX_BRICK 512

S16 NbBrickColon[NB_COLON];

/* When set, AffBrickBlock / AffBrickBlockOnly force the software AffGraph
   path and skip GpuRenderer_DrawBrick. AffGrille_BuildScreenPlate sets this
   so the Screen plate (AFF_ALL under GpuScene, and the 2D modals) rasterizes
   without submitting a second FBO batch. */
static S32 s_swPlateBricks = 0;

typedef struct
{
    S16 Xm;
    S16 Ym;
    S16 Zm;
    S16 Xs; /* screen X — stored explicitly so DrawOverBrick can re-blit at the exact
              same position the original AffBrickBlock paint used. The col index
              alone is insufficient when Map2Screen's iso origin offset is not a
              multiple of 24 (col*24-24 then loses the remainder, off-by-up-to-23
              from the original XScreen — manifests as iso bricks 'jittering' under
              DrawOverBrick at non-traditional render widths). At the historical
              640x480 the offset is 288 which is 12*24 so the legacy col*24-24
              reconstruction was exact. */
    S16 Ys;
    S16 Brick;
    S16 Col;

} T_COLONB;

T_COLONB ListBrickColon[NB_COLON][MAX_BRICK];

U8 *BufferMaskBrick = NULL;
S32 NbBlock;
S32 DxBlock, DyBlock, DzBlock;

S32 ForbidenBrick = 0;

U8 CodeJeu = 0;
S32 XMap = 0, YMap = 0, ZMap = 0;
S32 XScreen = 0, YScreen = 0;
PTR_U8 BufCube = 0;
PTR_U8 BufMap = 0;
PTR_U8 TabBlock = 0;
PTR_U8 BufferBrick = 0;

extern S32 Nxw, Nyw, Nzw;
//void	ReajustPos( U8 col ) ;
/*--------------------------------------------------------------------------*/
typedef struct
{
    U16 Gri_Start;                //	Index of GRI
    U16 Grm_Start;                //	Index of GRM
    U16 Bll_Start;                //	Index of BLL
    U16 Brk_Start;                //	Index of BRK
    U16 Max_Brk;                  //	Nb Brk
    U16 ForbidenBrick;            //	NEW : Brick Interdite
    U32 Max_Size_Gri;             //	Max Size Gri
    U32 Max_Size_Bll;             //	Max Size Bll
    U32 Max_Size_Brick_Cube;      //	Max Ideal Style Size
    U32 Max_Size_Mask_Brick_Cube; //	Max Size Mask

} T_BKG_HEADER;

T_BKG_HEADER BkgHeader;

// The bank header is little-endian on disk: 6 U16 then 4 U32, no padding.
static void BkgHeaderFromLE(T_BKG_HEADER *h) {
    U8 raw[sizeof(T_BKG_HEADER)];
    memcpy(raw, h, sizeof(raw));
    h->Gri_Start = ReadLE_U16(raw + 0);
    h->Grm_Start = ReadLE_U16(raw + 2);
    h->Bll_Start = ReadLE_U16(raw + 4);
    h->Brk_Start = ReadLE_U16(raw + 6);
    h->Max_Brk = ReadLE_U16(raw + 8);
    h->ForbidenBrick = ReadLE_U16(raw + 10);
    h->Max_Size_Gri = ReadLE_U32(raw + 12);
    h->Max_Size_Bll = ReadLE_U32(raw + 16);
    h->Max_Size_Brick_Cube = ReadLE_U32(raw + 20);
    h->Max_Size_Mask_Brick_Cube = ReadLE_U32(raw + 24);
}

typedef struct
{
    U8 My_Bll;        //	Index Style ( + Bll_Start )
    U8 My_Grm;        //	Index Grm ( + Grm_Start )
    U8 UsedBlock[32]; //	Bluck Used in Bll ( Bits )

} T_GRI_HEADER;

T_GRI_HEADER *GriHeader;
/*--------------------------------------------------------------------------*/
/*══════════════════════════════════════════════════════════════════════════*
	     █   █ █▀▀▀█ █▀▀▀█       █▀▀█  █▀▀▀█  █    █▀▀▀▀ █  ▄▀
	     ██▀▀█ ██ ▄█ ██▀█▀       ██▀▀█ ██▀█▀  ██   ██    ██▀▄
	     ▀▀  ▀ ▀▀▀▀  ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀  ▀  ▀▀   ▀▀▀▀▀ ▀▀  ▀
 *══════════════════════════════════════════════════════════════════════════*/
#define MAX_BRICK_GAME 20000L
#define OFFSET_BUFFER_FLAG 153800L

/*--------------------------------------------------------------------------*/
S32 LoadUsedBrick() {
    U32 i, j, b;
    U8 *pt;
    U8 *ptb;
    U8 *ptw;   // a block's bricks: 4 bytes each after its 3-byte header, the brick number (U16 LE) last
    U8 *ptoff; // the brick bank's offset table: U32 LE, like any sprite bank AffGraph draws
    U8 *ptdata;
    U32 offset;
    U32 maxbrk;
    U32 brick;
    U32 offseek;
    U8 *ptseek;
    U32 handle;
    U16 *tabflag;
    U16 *ptflag;
    U32 min, max;
    U8 *ptdecomp;
    COMPRESSED_HEADER header;
    S32 nbbrick;
    char tmpFilePath[ADELINE_MAX_PATH];

    tabflag = (U16 *)((U8 *)Screen + OFFSET_BUFFER_FLAG);

    memset(tabflag, 0, MAX_BRICK_GAME * 2L); /* Table de U16 pour NewNumBrick */

    min = 60000;
    max = 0;

    //-------------------------------------- Premiere Passe, Préparation ptflag

    pt = GriHeader->UsedBlock; /* Debut de Used Block */

    nbbrick = 0;

    for (i = 1; i < 256; i++) {
        b = pt[i >> 3] & (1 << (7 - (i & 7))); /*	Recup Bit Block	*/
        if (!b)
            continue;

        ptb = GetAdrBlock(i - 1);
        ptw = ptb + 5;                           /* Jump dx dy dz et collis */
        maxbrk = *ptb * *(ptb + 1) * *(ptb + 2); /* dx*dy*dz*/

        for (j = 0; j < maxbrk; j++, ptw += 4) {
            brick = ReadLE_U16(ptw);

            if (brick) {
                brick--;

                if (brick < min)
                    min = brick;
                if (brick > max)
                    max = brick;

                if (tabflag[brick] == 0) {
                    nbbrick++;
                    tabflag[brick] = 1;
                }
            }
        }
    }

    //-------------------------------------- Deuxieme Passe, Load Brick

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, BKG_HQR_NAME);
    handle = OpenRead(tmpFilePath);
    if (!handle)
        return (0L);

    Seek(handle, BkgHeader.Brk_Start << 2, SEEK_FROM_START); // Begin offsets Brk

    Read(handle, Screen, BkgHeader.Max_Brk << 2); // Read Offsets Brk

    ptflag = tabflag + min;

    ptoff = BufferBrick;

    offset = (nbbrick + 1) * 4L;

    WriteLE_U32(ptoff, offset); /* First Offset        */
    ptoff += 4;

    ptdata = BufferBrick + offset; /* Jump nbbrick+1 Offset	*/

    nbbrick = 0;

    ptseek = (U8 *)Screen; // the file's brick offsets, U32 LE

    for (i = min; i <= max; i++, ptflag++) {
        if (*ptflag) {
            nbbrick++;              /*	One More*/
            *ptflag = (S16)nbbrick; /*	Brick+1, for BLL */
            offseek = ReadLE_U32(ptseek + i * 4);
            Seek(handle, offseek, SEEK_FROM_START);
            Read(handle, &header, sizeof(header));
            HQR_HeaderFromLE(&header);
            switch (header.CompressMethod) {
            case 0: //	No compression
                Read(handle, ptdata, header.SizeFile);
                break;
            case 1: //	Compression LZSS
                ptdecomp = ptdata + header.SizeFile - header.CompressedSizeFile + 500;
                Read(handle, ptdecomp, header.CompressedSizeFile);
                //					ExpandLZSS( ptdecomp, ptdata, header.SizeFile )	;
                ExpandLZ(ptdata, ptdecomp, header.SizeFile, 2);
                break;
            }
            ptdata += header.SizeFile;
            offset += header.SizeFile;
            WriteLE_U32(ptoff, offset);
            ptoff += 4;
        }
    }

    //-------------------------------------- Troisieme passe, Rename Block

    pt = GriHeader->UsedBlock; /* Debut de Used Block */

    for (i = 1; i < 256; i++) {
        b = pt[i >> 3] & (1 << (7 - (i & 7))); /*	Recup Bit Block	*/
        if (!b)
            continue;

        ptb = GetAdrBlock(i - 1);
        ptw = ptb + 5;                           /* Jump dx dy dz et collis */
        maxbrk = *ptb * *(ptb + 1) * *(ptb + 2); /* dx*dy*dz*/

        for (j = 0; j < maxbrk; j++, ptw += 4) {
            brick = ReadLE_U16(ptw);
            if (brick)
                WriteLE_U16(ptw, tabflag[brick - 1]);
        }
    }

    Close(handle);

    ForbidenBrick = tabflag[BkgHeader.ForbidenBrick];

    return (offset);
}
/*-------------------------------------------------------------------------*/
void InitGrille(U32 numcube) {
    U32 id_gri;
    U32 id_bll;
    char tmpFilePath[ADELINE_MAX_PATH];

    numcube = TabAllCube[numcube].Num; //	Indirection

    id_gri = BkgHeader.Gri_Start + numcube;

    GriHeader = (T_GRI_HEADER *)BufMap;

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, BKG_HQR_NAME);
    Load_HQR(tmpFilePath, BufMap, id_gri);

    ManageSystem(); // for streaming

    id_bll = BkgHeader.Bll_Start + GriHeader->My_Bll; //+numcube

    Load_HQR(tmpFilePath, TabBlock, id_bll);

    //----------------------------------------------	NEW
    if (!LoadUsedBrick())
        return;
    /* BufferBrick was rewritten for this cube: hand the bank to the GPU
       brick path (no-op until GpuScene is on). */
    GpuRenderer_SetBrickBank(BufferBrick);
    //----------------------------------------------

    ManageSystem(); // for streaming

    CreateMaskGph(BufferBrick, BufferMaskBrick);

    ManageSystem(); // for streaming

    NbBlock = ReadLE_U32(TabBlock) / 4;

    CopyMapToCube();

    ManageSystem(); // for streaming

    RedrawGRMs(); // au cas ou il y ait des GRMs actives

    return;
}

/*--------------------------------------------------------------------------*/
void FreeGrille() {
    GpuRenderer_SetBrickBank(NULL);
}
/*-------------------------------------------------------------------------*/
/*══════════════════════════════════════════════════════════════════════════*
		   █▀▀▀▀ ██▄ █ █▀▀▀▄       █   █ █▀▀▀█ █▀▀▀█
		   ██▀▀  ██▀██ ██  █       ██▀▀█ ██ ▄█ ██▀█▀
		   ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀        ▀▀  ▀ ▀▀▀▀  ▀▀  ▀
 *══════════════════════════════════════════════════════════════════════════*/
/*--------------------------------------------------------------------------*/
/*══════════════════════════════════════════════════════════════════════════*
	     █▀▀▀▀ █   █ ██▄ █ █▀▀▀▀ ▀▀█▀▀  █    █▀▀▀█ ██▄ █ ██▀▀▀
	     ██▀▀  ██  █ ██▀██ ██      ██   ██   ██  █ ██▀██ ▀▀▀▀█
	     ▀▀    ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀   ▀▀   ▀▀   ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

/*--------------------------------------------------------------------------*/
U8 *GetAdrColonneMap(S32 x, S32 z) {
    U32 offset;

    offset = ReadLE_U16(BufMap + sizeof(T_GRI_HEADER) + (x + (z * SIZE_CUBE_Z)) * 2);

    return (BufMap + sizeof(T_GRI_HEADER) + offset);
}
/*--------------------------------------------------------------------------*/
U8 *GetAdrColonneCube(S32 x, S32 z) {
    U32 offset;

    offset = (x * SIZE_CUBE_Y * 2) + (z * SIZE_CUBE_Z * SIZE_CUBE_Y * 2);

    return (BufCube + offset);
}

/*--------------------------------------------------------------------------*/
U8 WorldColBrickVisible(S32 oldx, S32 oldy, S32 oldz,
                        S32 xw, S32 yw, S32 zw) {
    U8 col = GetWorldColBrickVisible(xw, yw, zw);

    if (col)
        return (col);

    if (abs(xw - oldx) >= SIZE_BRICK_XZ
                              OR abs(yw - oldy) >= SIZE_BRICK_Y
                                                       OR abs(zw - oldz) >= SIZE_BRICK_XZ) {
        return (WorldColBrickVisible(oldx, oldy, oldz,
                                     oldx + (xw - oldx) / 2,
                                     oldy + (yw - oldy) / 2,
                                     oldz + (zw - oldz) / 2));
    }

    return (0); // Ok, cette fois, on est sûr !:)
}

/*--------------------------------------------------------------------------*/
/*U8	WorldColBrickVisible( S32 xw, S32 yw, S32 zw )
{
	if( GetBlockBrick( xw, yw, zw ) )
	{
		return( WorldColBrick( xw, yw, zw ) ) ;
	}
	else	return 0 ;
}
*/

/*--------------------------------------------------------------------------*/

void GetShadow(S32 xw, S32 yw, S32 zw) {
    S32 xm, ym, zm;
    U8 *ptc;
    S32 y;
    U8 *adr;
    S32 block;

    xm = xw / SIZE_BRICK_XZ;
    ym = yw / SIZE_BRICK_Y;
    zm = zw / SIZE_BRICK_XZ;

    ShadowX = Nxw = xw;
    ShadowZ = Nzw = zw;

    if (ym >= SIZE_CUBE_Y) // au-dessus du plafond de la map
    {
        ym = SIZE_CUBE_Y - 1;
    }

    /*	Seul le plafond etait borne. xm et zm servaient tels quels, donc une
        position hors de la grille du cube faisait pointer ptc hors de BufCube,
        et le bloc lu la donnait un GetAdrBlock() n'importe ou. On borne comme
        pour ym: a l'interieur de la grille, ces tests ne changent rien. */
    if (xm < 0)
        xm = 0;
    if (xm >= SIZE_CUBE_X)
        xm = SIZE_CUBE_X - 1;

    if (zm < 0)
        zm = 0;
    if (zm >= SIZE_CUBE_Z)
        zm = SIZE_CUBE_Z - 1;

    if (ym < 0)
        ym = 0;

    ptc = BufCube + ym * 2 + (xm * SIZE_CUBE_Y * 2) + (zm * SIZE_CUBE_X * SIZE_CUBE_Y * 2);

    for (y = ym; y > 0; y--) {
        if (*ptc != 0)
            break;
        ptc -= 2;
    }

    XMap = xm;
    YMap = y;
    ZMap = zm;

    Nyw = (y + 1) * SIZE_BRICK_Y;

    ShadowCol = 0;

    if (*ptc != 0) {
        block = (*ptc++) - 1;
        adr = GetAdrBlock(block);
        adr += HEADER_BLOCK;
        adr += (*ptc) << 2; /* 4 Bytes to Jump	*/
        ShadowCol = *adr;
        ReajustPos(ShadowCol);
    }

    ShadowY = AdjustShadowObjects(xw, zw, Nyw, yw);
}

/*──────────────────────────────────────────────────────────────────────────*/
/*--------------------------------------------------------------------------*/
S32 ProjectShadow(T_SORT *ptrs, S32 beta) {
    S32 xmin, zmin, xmax, zmax, xw, yw, zw;
    S32 ys, cy;
    S32 altitude_ref;
    S32 demix, demiz;

    ClearScreenMinMax();

    xw = ptrs->Xw;
    yw = ptrs->Yw;
    zw = ptrs->Zw;

    xmin = ptrs->XMin - xw;
    zmin = ptrs->ZMin - zw;
    xmax = ptrs->XMax - xw;
    zmax = ptrs->ZMax - zw;

    demix = (xmin + xmax) / 2;
    demiz = (zmin + zmax) / 2;

    // inclure ici la gestion des objets du decors
    altitude_ref = AdjustShadowObjects(xw, zw, yw, yw);

    Rotate(demix, zmin, beta);

    X0 += xw;
    Z0 += zw;
    ys = altitude_ref + SIZE_BRICK_Y;

    GetShadow(X0, ys, Z0);
    cy = AdjustShadowObjects(X0, Z0, ShadowY, yw);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    if (!LongProjectPoint(X0, cy, Z0))
        return FALSE;
    XS0 = Xp;
    YS0 = Yp;
    AdjustScreenMinMax();

    Rotate(xmin, demiz, beta);

    X0 += xw;
    Z0 += zw;

    GetShadow(X0, ys, Z0);
    cy = AdjustShadowObjects(X0, Z0, ShadowY, yw);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    if (!LongProjectPoint(X0, cy, Z0))
        return FALSE;
    XS1 = Xp;
    YS1 = Yp;
    AdjustScreenMinMax();

    Rotate(demix, zmax, beta);

    X0 += xw;
    Z0 += zw;

    GetShadow(X0, ys, Z0);
    cy = AdjustShadowObjects(X0, Z0, ShadowY, yw);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    if (!LongProjectPoint(X0, cy, Z0))
        return FALSE;
    XS2 = Xp;
    YS2 = Yp;
    AdjustScreenMinMax();

    Rotate(xmax, demiz, beta);

    X0 += xw;
    Z0 += zw;

    GetShadow(X0, ys, Z0);
    cy = AdjustShadowObjects(X0, Z0, ShadowY, yw);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    if (!LongProjectPoint(X0, cy, Z0))
        return FALSE;
    XS3 = Xp;
    YS3 = Yp;
    AdjustScreenMinMax();

    UnsetClip();
    SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);

    return TRUE;
}

/*══════════════════════════════════════════════════════════════════════════*
		   █▄ ▄█ █▀▀▀▀ █▄ ▄█ █▀▀▀█  █    █▀▀▀█ █▀▀▀▀
		   ██▀ █ ██▀▀  ██▀ █ ██  █  ██   ██▀█▀ ██▀▀
		   ▀▀  ▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀  ▀▀   ▀▀  ▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

U32 CreateMaskGph(U8 *ptsrc, U8 *ptdst) {
    U8 *ptd;
    U32 nbg, off;
    U32 *ptoff;
    U32 size, i;

    ptoff = (U32 *)ptdst;

    off = ReadLE_U32(ptsrc); /*	First Offset Src	*/

    *ptoff++ = off; /*	First Offset	*/

    ptd = ptdst + off;

    nbg = (off - 4) >> 2; /*	Nombre de Graph	*/

    for (i = 0; i < nbg; i++) {
        size = CalcGraphMsk(i, ptsrc, ptd);

        off += size;    /*	Maj Offset	*/
        *ptoff++ = off; /*	Write Offset 	*/
        ptd += size;    /*	Maj Pt Dest	*/
    }
    return (off);
}

/*-------------------------------------------------------------------------*/
void CopyMapToCube() {
    U8 *pts, *ptd;
    S32 x, z;

    /*-------------- Copy -------------------------*/
    for (z = 0; z < SIZE_CUBE_Z; z++) {
        for (x = 0; x < SIZE_CUBE_X; x++) {
            pts = GetAdrColonneMap(x, z);
            ptd = GetAdrColonneCube(x, z);

            DecompColonne(pts, ptd);
        }
    }
}
/*──────────────────────────────────────────────────────────────────────────*/
//	Plus grande SizeFile sur une plage de fiches HQR.
//
//	HQF_LoadClose() pose la lecture compressée à ptrdest + SizeFile -
//	CompressedSizeFile + RECOVER_AREA, donc une destination doit tenir
//	SizeFile + RECOVER_AREA octets, pas SizeFile. Sizing a buffer from the
//	background header's declared maximum assumes that maximum is true of the
//	data, and it is not: the GOG master's largest map is 27153 bytes against a
//	Max_Size_Gri of 27151, which puts the tail of that read one byte into
//	TabBlock, the region that follows BufMap. Measure the fiches instead.
static U32 MaxResSize(const char *name, U32 first, U32 last) {
    COMPRESSED_HEADER header;
    U32 handle, offset, i;
    U32 biggest = 0;
    S32 tablesize = 0;
    U8 raw[4];

    handle = OpenRead(name);
    if (!handle)
        return 0;

    Read(handle, raw, 4); //	le premier offset donne la taille de la table
    tablesize = ReadLE_S32(raw);

    for (i = first; i < last && (S32)(i * 4) < tablesize; i++) {
        Seek(handle, i * 4, SEEK_FROM_START);
        Read(handle, raw, 4);
        offset = ReadLE_U32(raw);
        if (!offset)
            continue;

        Seek(handle, offset, SEEK_FROM_START);
        Read(handle, &header, sizeof(header));
        HQR_HeaderFromLE(&header);

        if (header.SizeFile > biggest)
            biggest = header.SizeFile;
    }

    Close(handle);

    return biggest;
}
/*──────────────────────────────────────────────────────────────────────────*/
void InitBufferCube() {
    S32 intmem;
    U32 realgri, realbll;
    char tmpFilePath[ADELINE_MAX_PATH];

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, BKG_HQR_NAME);

    //	pas de RECOVER_AREA car BkgHeader en stored et pas en LZSS
    Load_HQR(tmpFilePath, &BkgHeader, 0); // HEADER
    BkgHeaderFromLE(&BkgHeader);

    // 	pas de RECOVER_AREA car TabAllCube en stored et pas en LZSS
    Load_HQR(tmpFilePath, (void *)TabAllCube, BkgHeader.Brk_Start + BkgHeader.Max_Brk);

    // 	Calcul des tailles nécessaires
    intmem = (BkgHeader.Max_Size_Brick_Cube + RECOVER_AREA)    // BufferBrick
             + (SIZE_CUBE_X * SIZE_CUBE_Y * SIZE_CUBE_Z * 2L); // BufCube

    //	PtrZBuffer sert aussi pour les décors intérieurs. The Z-buffer floor
    //	is set by Mem_ConfigureScreenBuffers() before InitMainBuffer runs (the
    //	SIZE_Z_BUFFER macro needs ModeDesiredX which isn't valid yet here);
    //	only grow above that floor if the cube's brick + cube data needs more.
    if (intmem > ListMem[MEM_PTR_ZBUFFER].Size)
        ListMem[MEM_PTR_ZBUFFER].Size = intmem;

    realgri = MaxResSize(tmpFilePath, BkgHeader.Gri_Start, BkgHeader.Grm_Start);
    if (realgri < BkgHeader.Max_Size_Gri)
        realgri = BkgHeader.Max_Size_Gri;

    realbll = MaxResSize(tmpFilePath, BkgHeader.Bll_Start, BkgHeader.Brk_Start);
    if (realbll < BkgHeader.Max_Size_Bll)
        realbll = BkgHeader.Max_Size_Bll;

    /*	LoadUsedBrick() scratches its brick renumbering table into Screen at a
        fixed offset (OFFSET_BUFFER_FLAG), from a time when the framebuffer was
        always 640x480. The render resolution is now a player setting, and the
        catalog offers 320x200, 320x240 and 400x300, all of them smaller than
        where that table ends. Floor the framebuffer allocation so the table
        stays inside it, otherwise the memset runs off the end of Screen and
        into BufferMaskBrick, BufMap and TabBlock on every cube load. */
    if (ListMem[MEM_SCREEN].Size < (S32)(OFFSET_BUFFER_FLAG + MAX_BRICK_GAME * 2L))
        ListMem[MEM_SCREEN].Size = (S32)(OFFSET_BUFFER_FLAG + MAX_BRICK_GAME * 2L);

    ListMem[MEM_BUFFER_MASK_BRICK].Size = BkgHeader.Max_Size_Mask_Brick_Cube;
    ListMem[MEM_BUF_MAP].Size = realgri + RECOVER_AREA;
    ListMem[MEM_TAB_BLOCK].Size = realbll + RECOVER_AREA;
}

/*══════════════════════════════════════════════════════════════════════════*
		   █▀▀▀▄  █    ██▀▀▀ █▀▀▀█ █     █▀▀▀█ █  ▄▀
		   ██  █  ██   ▀▀▀▀█ ██▀▀▀ ██    ██▀▀█ ██▀
		   ▀▀▀▀   ▀▀   ▀▀▀▀▀ ▀▀    ▀▀▀▀▀ ▀▀  ▀ ▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

/*──────────────────────────────────────────────────────────────────────────*/
/* THE ROOM AT THE INTERIOR VIEW'S SCALE (ISOVIEW.H).
 *
 * A brick is pre-rendered pixel art, blitted (AffGraph) rather than projected,
 * so a scale other than ISO_SCALE_ONE draws it here instead: each screen pixel
 * takes the one 1997 pixel it falls on. The mapping is global, from the lattice
 * origin rather than from each brick's rounded corner, so neighbouring bricks
 * meet exactly as they do at 480 lines and the room is the 1997 room enlarged,
 * with no seam or doubled column at a fractional scale such as 2.25. A brick's
 * place in that 1997 room is its lattice position (Map2Screen's 24/12/15 steps,
 * before the scale) plus its hot spot. */

/* The lattice origin on screen: Map2Screen's shim plus the interior follow's
   pan, which the scale does not move. */
static void IsoLatticeOrigin(S32 *ox, S32 *oy) {
    S32 panX, panY;

    FollowCamIsoPan(&panX, &panY);
    *ox = ((S32)ModeDesiredX / 2 - 32) + panX;
    *oy = ((S32)ModeDesiredY / 2 - 14) + panY;
}

/* A brick's lattice position in 1997 pixels from the origin. */
static void IsoLatticeNative(S32 x, S32 y, S32 z, S32 *nx, S32 *ny) {
    *nx = 24 * (x - z);
    *ny = 12 * (z + x) - 15 * y;
}

/* floor(a / b) for b > 0, a of either sign. */
static S32 IsoFloorDiv(S64 a, S64 b) {
    return (S32)(a >= 0 ? a / b : -((-a + b - 1) / b));
}

/* The first screen offset from the origin whose 1997 pixel is at or past n. */
static S32 IsoFirstPixel(S32 n) {
    return -IsoFloorDiv(-(S64)n * IsoScale, ISO_SCALE_ONE);
}

/* One image of an AffGraph bank decoded to raw pixels, 0 transparent: deltas
   are U8, so it fits 255 x 255. */
static U8 s_isoRaw[256 * 256];

static void IsoDecodeImage(const U8 *bank, S32 index, U8 *dx, U8 *dy, S8 *hx, S8 *hy) {
    const U8 *data = bank + ReadLE_U32(bank + index * 4);
    const U8 *g = data + 4;
    S32 line, b;

    *dx = data[0];
    *dy = data[1];
    *hx = (S8)data[2];
    *hy = (S8)data[3];
    memset(s_isoRaw, 0, (size_t)*dx * *dy);

    for (line = 0; line < *dy; line++) {
        U8 nbBlock = *g++;
        U8 *row = s_isoRaw + line * *dx;
        S32 xpix = 0;

        for (b = 0; b < nbBlock; b++) {
            U8 control = *g;
            S32 counter = (control & 0x3F) + 1;

            switch (control >> 6) {
            case 0: /* skip */
                g++;
                xpix += counter;
                break;
            case 1: /* literal pixels */
                g++;
                while (counter-- > 0) {
                    U8 c = *g++;
                    if (xpix < *dx) /* a run past the row's width is dropped, not written past it */
                        row[xpix] = c;
                    xpix++;
                }
                break;
            default: /* one colour repeated */
                for (; counter > 0; counter--, xpix++) {
                    if (xpix < *dx)
                        row[xpix] = g[1];
                }
                g += 2;
                break;
            }
        }
    }
}

/* Draw image `index` of `bank` at the view's scale into Log, inside the clip
   window: its 1997 pixel (nx, ny) from the screen point (ox, oy), plus its hot
   spot, is where the scale grows it from. With `from` set, the image is only the
   mask: its pixels copy `from` (the Screen plate) into Log, as CopyMask does at
   ISO_SCALE_ONE for a wall in front of an actor. Leaves ScreenXMin..ScreenYMax
   on the image's whole box, as AffGraph does. */
static void IsoBlitImageAt(const U8 *bank, S32 index, S32 ox, S32 oy, S32 nx, S32 ny, const U8 *from) {
    U8 dx, dy;
    S8 hx, hy;
    S32 x0, x1, y0, y1, px, py;
    U8 *log = (U8 *)Log;

    IsoDecodeImage(bank, index, &dx, &dy, &hx, &hy);

    nx += hx;
    ny += hy;
    x0 = ox + IsoFirstPixel(nx);
    x1 = ox + IsoFirstPixel(nx + dx); /* exclusive */
    y0 = oy + IsoFirstPixel(ny);
    y1 = oy + IsoFirstPixel(ny + dy);
    ScreenXMin = x0;
    ScreenYMin = y0;
    ScreenXMax = x1 - 1;
    ScreenYMax = y1 - 1;
    if (x0 < ClipXMin)
        x0 = ClipXMin;
    if (x1 > ClipXMax + 1)
        x1 = ClipXMax + 1;
    if (y0 < ClipYMin)
        y0 = ClipYMin;
    if (y1 > ClipYMax + 1)
        y1 = ClipYMax + 1;

    if (x0 >= x1)
        return;

    /* The 1997 column of the first pixel, then stepped: each screen pixel is
       ISO_SCALE_ONE / IsoScale of a 1997 one, carried in `rem`. */
    S64 n0 = (S64)(x0 - ox) * ISO_SCALE_ONE;
    S32 u0 = IsoFloorDiv(n0, IsoScale);
    S32 rem0 = (S32)(n0 - (S64)u0 * IsoScale);

    for (py = y0; py < y1; py++) {
        S32 v = IsoFloorDiv((S64)(py - oy) * ISO_SCALE_ONE, IsoScale) - ny;
        const U8 *src = s_isoRaw + v * dx;
        U8 *dst = log + TabOffLine[py];
        const U8 *plate = from ? from + TabOffLine[py] : NULL;
        S32 u = u0 - nx, rem = rem0;

        for (px = x0; px < x1; px++) {
            U8 c = src[u];

            if (c)
                dst[px] = plate ? plate[px] : c;
            rem += ISO_SCALE_ONE;
            while (rem >= IsoScale) {
                rem -= IsoScale;
                u++;
            }
        }
    }
}

/* A brick or its mask, from the lattice origin: (nx, ny) is its lattice position. */
static void IsoBlitImage(const U8 *bank, S32 index, S32 nx, S32 ny, const U8 *from) {
    S32 ox, oy;

    IsoLatticeOrigin(&ox, &oy);
    IsoBlitImageAt(bank, index, ox, oy, nx, ny, from);
}

/* GRILLE.H. */
void AffGraphIso(S32 index, S32 xs, S32 ys, const void *bank) {
    if (IsoScale == ISO_SCALE_ONE) {
        AffGraph(index, xs, ys, bank);
        return;
    }
    IsoBlitImageAt((const U8 *)bank, index, xs, ys, 0, 0, NULL);
}

/* Does a bucketed brick reach the clip window's rows? The 1997 test, at
   ISO_SCALE_ONE, takes every brick as 38 rows from its Ys; at a scale the
   brick's own rows, scaled, with a row to spare either side for the rounding. */
static S32 BrickOverlapsClipY(const T_COLONB *b) {
    S32 top, bot;

    if (IsoScale == ISO_SCALE_ONE)
        return b->Ys + 38 > ClipYMin AND b->Ys <= ClipYMax;

    const U8 *data = BufferBrick + ReadLE_U32(BufferBrick + b->Brick * 4);
    top = b->Ys + ISO_PX((S8)data[3]) - 1;
    bot = top + ISO_PX(data[1]) + 2;
    return bot > ClipYMin AND top <= ClipYMax;
}

/* Rows and columns a brick can reach past its rounded extent at a scale:
   IsoBlitImageAt places pixels by rounding up from the lattice origin while
   the culls and column buckets take the lengths rounded down. None at
   ISO_SCALE_ONE. */
static S32 IsoSlack(void) {
    return IsoScale == ISO_SCALE_ONE ? 0 : 2;
}

/* A brick of the room at the interior view's scale; (x, y, z) from the cube's
   start, as Map2Screen takes them. */
static void AffBrickIso(S32 brick, S32 x, S32 y, S32 z) {
    S32 nx, ny;

    IsoLatticeNative(x, y, z, &nx, &ny);
    IsoBlitImage(BufferBrick, brick, nx, ny, NULL);
}

/* Recouvrement: paste one front-wall brick over the actor. The source is the
   software room plate in Screen — the composited room, which is the pixel the
   wall must show: where two bricks overlap on screen the plate holds the
   depth-winning neighbour, not necessarily this brick's own texels. The paste
   lands in Log, so it sits above Log sprites and FBO bodies alike, which is
   what puts the wall in front of the actor when the room is batched into the
   FBO. Screen keeps that plate because AffScene rebuilds it at AFF_ALL under
   GpuRenderer_IsSceneInterior (Cls leaves Log empty there, and mirroring an
   empty Log would paste zeros over the actor). */
static void ReBlitOverActorBrick(const T_COLONB *ptrlbc) {
    if (IsoScale != ISO_SCALE_ONE) { /* the same paste at the interior view's scale */
        S32 nx, ny;

        IsoLatticeNative(ptrlbc->Xm - StartXCube, ptrlbc->Ym - StartYCube, ptrlbc->Zm - StartZCube, &nx, &ny);
        IsoBlitImage(BufferBrick, ptrlbc->Brick, nx, ny, (const U8 *)Screen);
        return;
    }
    CopyMask(ptrlbc->Brick, ptrlbc->Xs, ptrlbc->Ys, BufferMaskBrick, Screen);
}

void DrawOverBrick(S32 xm, S32 ym, S32 zm) {
    register T_COLONB *ptrlbc;
    S32 col, i;
    S32 startcol, endcol;
    S32 xw, yw, zw;
    S32 recouvre;

    // Bias -2, not -1: a wall one iso-cube south of the actor projects to
    // XScreen = actor_iso_XScreen - 24, i.e. col = actor_iso_col - 1. The
    // historical -1 only catches that wall when the actor's iso center happens
    // to land on a col-bucket boundary — true at widths where
    // (ModeDesiredX/2 - 32) % 24 == 0 (640 / 1024 / 1600). At 768 (offset
    // 352 = 14*24 + 16) the actor's iso center lands inside a col bucket and
    // the clip-derived `col(ClipXMin) - 1` sits in the *same* col as the
    // actor, missing the south-wall col entirely — DrawOverBrick never re-blits
    // those walls and they appear under the actor. -2 reliably covers one
    // extra col regardless of alignment. The extra col is a free harmless
    // scan when no walls live in it; when walls do live in it but don't
    // overlap the actor, CopyMask paints offscreen of the actor (same
    // wasted-CPU pattern the 640 build was already doing). See
    // WIDESCREEN_HARDCODED_DIMS_AUDIT.md.
    S32 isoCol = ISO_PX(24);                                            /* a half brick's columns at the interior view's scale */
    startcol = (ClipXMin + isoCol) / isoCol - 2 - (IsoSlack() ? 1 : 0); /* one more at a scale: IsoSlack */
    if (startcol < 0)
        startcol = 0;
    endcol = (ClipXMax + isoCol) / isoCol;

    for (col = startcol; col <= endcol; col++) {
        ptrlbc = &ListBrickColon[col][0];

        for (i = 0; i < NbBrickColon[col]; i++) {
            /* bricks devant */
            if (BrickOverlapsClipY(ptrlbc)) {
                recouvre = FALSE;

                // essai correction bugs escaliers
                //			if( WorldColBrick(ptrlbc->Xm*SIZE_BRICK_XZ,ptrlbc->Ym*SIZE_BRICK_Y,ptrlbc->Zm*SIZE_BRICK_XZ) > 1 )
                if (ptrlbc->Col > 1) // collis complexe ?
                {
                    if (ptrlbc->Ym >= ym + 1) {
                        recouvre = TRUE;
                    }
                } else if (ptrlbc->Ym >= ym) {
                    recouvre = TRUE;
                }

                if (recouvre) {
                    xw = ptrlbc->Xm * SIZE_BRICK_XZ;
                    yw = ptrlbc->Ym * SIZE_BRICK_Y;
                    zw = ptrlbc->Zm * SIZE_BRICK_XZ;

                    if ((ptrlbc->Xm >= xm AND ptrlbc->Zm >= zm)
                            OR(ptrlbc->Xm > xm
                                                AND WorldColBrick(xw - SIZE_BRICK_XZ, yw, zw) !=
                               1
                                   //				AND WorldColBrick(xw,yw,zw+SIZE_BRICK_XZ)==1 )
                                   AND WorldColBrick(xw, yw, zw + SIZE_BRICK_XZ) >= 1)
                                OR(ptrlbc->Zm > zm
                                                    AND WorldColBrick(xw, yw, zw - SIZE_BRICK_XZ) !=
                                   1
                                       //				AND WorldColBrick(xw+SIZE_BRICK_XZ,yw,zw)==1 ) )
                                       AND WorldColBrick(xw + SIZE_BRICK_XZ, yw, zw) >= 1)) {
                        ReBlitOverActorBrick(ptrlbc);
                    }
                }
            }
            ptrlbc++;
        }
    }
}

/*--------------------------------------------------------------------------*/
/* recouvrement reel pour obj qui ne depassent pas la ZV */

void DrawOverBrick3(S32 xm, S32 ym, S32 zm, S32 ymax) {
    register T_COLONB *ptrlbc;
    S32 col, i;
    S32 startcol, endcol;

    // Bias -2 and clamp, as in DrawOverBrick: at widths where
    // (ModeDesiredX/2 - 32) % 24 != 0 a brick bucketed in column c (x from
    // 24c - 24 to 24c + 46) reaches up to 23 px into column c + 2, so it can
    // cover ClipXMin from two columns back, which -1 skips.
    S32 isoCol = ISO_PX(24);                                            /* a half brick's columns at the interior view's scale */
    startcol = (ClipXMin + isoCol) / isoCol - 2 - (IsoSlack() ? 1 : 0); /* one more at a scale: IsoSlack */
    if (startcol < 0)
        startcol = 0;
    endcol = (ClipXMax + isoCol) / isoCol;

    for (col = startcol; col <= endcol; col++) {
        ptrlbc = &ListBrickColon[col][0];

        for (i = 0; i < NbBrickColon[col]; i++, ptrlbc++) {
            /* bricks devant */
            if (BrickOverlapsClipY(ptrlbc)) {
                if (ptrlbc->Ym > ymax) {
                    if ((ptrlbc->Zm >= zm)
                            OR(ptrlbc->Xm >= xm)) {
                        ReBlitOverActorBrick(ptrlbc);
                    }
                } else if (ptrlbc->Ym >= ym) {
                    if ((ptrlbc->Zm == zm)
                            AND(ptrlbc->Xm == xm)) {
                        ReBlitOverActorBrick(ptrlbc);
                    }

                    if ((ptrlbc->Zm > zm)
                            OR(ptrlbc->Xm > xm)) {
                        ReBlitOverActorBrick(ptrlbc);
                    }
                }
            }
        }
    }
}

/*--------------------------------------------------------------------------*/
// recouvrement reel pour obj qui ne depassent pas la ZV
// GROSSE RUSTINE: Cage à la fin de LBA2 pour ne pas recouvrir l'objet avec
// les briques du sol en 0

void DrawOverBrickCage(S32 xm, S32 ym, S32 zm) {
    register T_COLONB *ptrlbc;
    S32 col, i;
    S32 startcol, endcol;

    // Bias -2 and clamp, as in DrawOverBrick: at widths where
    // (ModeDesiredX/2 - 32) % 24 != 0 a brick bucketed in column c (x from
    // 24c - 24 to 24c + 46) reaches up to 23 px into column c + 2, so it can
    // cover ClipXMin from two columns back, which -1 skips.
    S32 isoCol = ISO_PX(24);                                            /* a half brick's columns at the interior view's scale */
    startcol = (ClipXMin + isoCol) / isoCol - 2 - (IsoSlack() ? 1 : 0); /* one more at a scale: IsoSlack */
    if (startcol < 0)
        startcol = 0;
    endcol = (ClipXMax + isoCol) / isoCol;

    for (col = startcol; col <= endcol; col++) {
        ptrlbc = &ListBrickColon[col][0];

        for (i = 0; i < NbBrickColon[col]; i++, ptrlbc++) {
            /* bricks devant */
            if (BrickOverlapsClipY(ptrlbc)) {
                if (ptrlbc->Ym > 0 // diff ici avec DrawOverBrick3
                                 AND ptrlbc->Ym >= ym) {
                    if ((ptrlbc->Zm == zm)
                            AND(ptrlbc->Xm == xm)) {
                        ReBlitOverActorBrick(ptrlbc);
                    }

                    if ((ptrlbc->Zm > zm)
                            OR(ptrlbc->Xm > xm)) {
                        ReBlitOverActorBrick(ptrlbc);
                    }
                }
            }
        }
    }
}

/*--------------------------------------------------------------------------*/

/*--------------------------------------------------------------------------*/
/*	Un bloc contient dx*dy*dz entrees de 4 octets apres son entete. Rien ne
    bornait l'index brick des cellules, et une cellule qui pointe au dela lit
    l'entete du bloc suivant: le U16 recupere n'est pas un index de brique
    remappe, donc AffGraph() calcule bankgraph + un offset arbitraire.

    Les cellules de la carte tiennent toujours dans leur bloc. Celles qu'une GRM
    incruste, non: sur le cube 38 pres de la moitie des cellules non vides
    designent une brique au dela de son bloc, ce qui reste inexplique. En un
    seul gros bloc memoire, comme sur DOS, l'offset arbitraire retombait dans de
    la memoire allouee et dessinait n'importe quoi sans planter. Ici il sort. */
/*	Le banc de briques du cube commence par sa table d'offsets, donc son premier
    U32 vaut (nbbrick + 1) * 4: le compte se relit comme NbBlock se relit depuis
    TabBlock. Une entree de bloc qui n'a pas ete renumerotee garde un identifiant
    global (jusqu'a Max_Brk), qui depasse ce compte et envoie AffGraph lire une
    table d'offsets hors du banc. */
static S32 BrickInBank(S32 numbrick) {
    S32 packed;

    if (!BufferBrick)
        return FALSE;

    packed = (S32)(ReadLE_U32(BufferBrick) / 4) - 1;

    return numbrick >= 1 && numbrick <= packed;
}

static S32 BrickInsideBlock(const U8 *blockadr, S32 brick) {
    S32 extent;

    if (brick < 0)
        return FALSE;

    extent = (S32)blockadr[DXBLOCK] * (S32)blockadr[DYBLOCK] * (S32)blockadr[DZBLOCK];

    return brick < extent;
}
/*--------------------------------------------------------------------------*/
void AffBrickBlock(S32 block, S32 brick, S16 x, S16 y, S16 z) {
    U8 *adr;
    S32 nb, col;
    register T_COLONB *ptrlbc;
    S16 numbrick;
    U8 brickcol;

    adr = GetAdrBlock(block);

    if (!BrickInsideBlock(adr, brick))
        return; //	cellule hors de son bloc: rien de defini a dessiner

    adr += HEADER_BLOCK;

    adr += (brick << 2); /* 4 Bytes to Jump	*/
    brickcol = *adr;
    adr += 2;

    numbrick = ReadLE_U16(adr); /* & 32767 */

    if (numbrick AND numbrick != ForbidenBrick AND BrickInBank(numbrick)) {
        Map2Screen(x - StartXCube, y - StartYCube, z - StartZCube);

        // Left clip is -47 (one full brick width minus a pixel), not -24 (half-brick).
        // Many iso bricks have hotX=0 or +24 — their visible pixel range at XScreen=-32
        // is [0,15], 16 pixels on screen. The historical -24 threshold assumed
        // hotX=-24 and was silently correct only at widths where
        // (ModeDesiredX/2 - 32) % 24 == 0 (4:3 / 640: 288 = 12*24). At wider widths
        // the iso origin offset slides off that multiple and the rejected bricks
        // start having visible content. See WIDESCREEN_HARDCODED_DIMS_AUDIT.md.
        if (XScreen >= -ISO_PX(47) - IsoSlack() AND XScreen < (S32)ModeDesiredX AND YScreen >= -ISO_PX(38) - IsoSlack() AND YScreen < (S32)ModeDesiredY) {
            if (IsoScale != ISO_SCALE_ONE)
                AffBrickIso(numbrick - 1, x - StartXCube, y - StartYCube, z - StartZCube);
            /* GpuScene: submit as a batched FBO quad; FALSE keeps AffGraph.
               s_swPlateBricks forces AffGraph for the Screen plate pass. */
            else if (s_swPlateBricks
                         OR !GpuRenderer_DrawBrick(numbrick - 1, XScreen, YScreen,
                                                   GpuRenderer_IsoWorldZO(x, y, z))) {
                AffGraph(numbrick - 1, XScreen, YScreen, BufferBrick);
            }

            // For XScreen in [-47,-25], (XScreen+24)/24 truncates to 0, so
            // those bricks share column 0 and DrawOverBrick* can re-mask their
            // on-screen strip over an actor at the left edge. The same at the
            // interior view's scale, in its half bricks.
            S32 isoCol = ISO_PX(24);
            col = (XScreen + isoCol) / isoCol; /* 48 / 2 colonne intercalée */
            /* At a scale the cull's rounding can reach one column further left. */
            if (col < 0)
                col = 0;

            nb = NbBrickColon[col];

            ptrlbc = &ListBrickColon[col][nb];

            if (nb < MAX_BRICK) {
                ptrlbc->Xm = x;
                ptrlbc->Ym = y;
                ptrlbc->Zm = z;
                ptrlbc->Xs = (S16)XScreen;
                ptrlbc->Ys = (S16)YScreen;
                ptrlbc->Brick = (S16)(numbrick - 1);
                ptrlbc->Col = brickcol;
                NbBrickColon[col]++;
            } else
                Message("Arg MAX_BRICK Z BUFFER atteint", TRUE);
        }
    }
}

/*--------------------------------------------------------------------------*/
/*ptc = BufCube + y*2 + (x*SIZE_CUBE_Y*2) + (z*SIZE_CUBE_X*SIZE_CUBE_Y*2) ;*/

void AffGrille() {
    S32 block;
    U8 *ptc;
    S16 z, y, x;

    PtrProjectPoint(0, 0, 0);
    XpOrgw = Xp;
    YpOrgw = Yp;

    memset(NbBrickColon, 0, sizeof(S16) * NB_COLON);

    ptc = BufCube;
    for (z = 0; z < SIZE_CUBE_Z; z++) {
        for (x = 0; x < SIZE_CUBE_X; x++) {
            for (y = 0; y < SIZE_CUBE_Y; y++) {
                block = *ptc++;

                if (block) {
                    AffBrickBlock(block - 1, *ptc, x, y, z);
                }
                ptc++;
            }
        }
    }
}

/*══════════════════════════════════════════════════════════════════════════*
	  █     █▀▀▀█ █▀▀█  █  ▄▀ █▀▀▀█  █    ██▄ █ ▀▀█▀▀ █   █ █▀▀▀▀
	  ██    ██▀▀█ ██▀▀█ ██▀   ██▀█▀  ██   ██▀██   ██  ██▀▀█ ██▀▀
	  ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀ ▀▀    ▀▀  ▀  ▀▀   ▀▀  ▀   ▀▀  ▀▀  ▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

/*--------------------------------------------------------------------------*/
// Calcule les masques du Z-Buffer pour DrawOverBrick sans dessiner la
// brick
void AffBrickBlockColon(S32 block, S32 brick, S16 x, S16 y, S16 z) {
    U8 *adr;
    S32 nb, col;
    register T_COLONB *ptrlbc;
    S16 numbrick;
    U8 brickcol;

    adr = GetAdrBlock(block);

    if (!BrickInsideBlock(adr, brick))
        return; //	cellule hors de son bloc: rien de defini a dessiner

    adr += HEADER_BLOCK;

    adr += (brick << 2); /* 4 Bytes to Jump	*/
    brickcol = *adr;
    adr += 2;

    numbrick = ReadLE_U16(adr); /* & 32767 */

    if (numbrick AND numbrick != ForbidenBrick AND BrickInBank(numbrick)) {
        Map2Screen(x - StartXCube, y - StartYCube, z - StartZCube);

        // Same left cull as AffBrickBlock: a brick at -47..-25 still has
        // pixels on screen when the width is off the 24-px grid.
        if (XScreen >= -ISO_PX(47) - IsoSlack() AND XScreen < (S32)ModeDesiredX AND YScreen >= -ISO_PX(38) - IsoSlack() AND YScreen < (S32)ModeDesiredY) {
            S32 isoCol = ISO_PX(24);
            col = (XScreen + isoCol) / isoCol; /* 48 / 2 colonne intercalée */
            /* At a scale the cull's rounding can reach one column further left. */
            if (col < 0)
                col = 0;

            nb = NbBrickColon[col];

            ptrlbc = &ListBrickColon[col][nb];

            if (nb < MAX_BRICK) {
                ptrlbc->Xm = x;
                ptrlbc->Ym = y;
                ptrlbc->Zm = z;
                ptrlbc->Xs = (S16)XScreen;
                ptrlbc->Ys = (S16)YScreen;
                ptrlbc->Brick = (S16)(numbrick - 1);
                ptrlbc->Col = brickcol;
                NbBrickColon[col]++;

            } else
                Message("Arg MAX_BRICK Z BUFFER atteint", TRUE);
        }
    }
}

// Calcule le Z-Buffer pour le DrawOverBrick de toute la grille sans
// afficher les bricks
void AffGrilleOnly() {
    S32 block;
    U8 *ptc;
    U8 *adr;
    S16 z, y, x;
    U8 codejeu;

    PtrProjectPoint(0, 0, 0);
    XpOrgw = Xp;
    YpOrgw = Yp;

    memset(NbBrickColon, 0, sizeof(S16) * NB_COLON);

    ptc = BufCube;

    for (z = 0; z < SIZE_CUBE_Z; z++) {
        for (x = 0; x < SIZE_CUBE_X; x++) {
            for (y = 0; y < SIZE_CUBE_Y; y++) {
                block = *ptc++;

                if (block) {
                    block--;

                    //-------------------
                    adr = GetAdrBlock(block);
                    adr += (HEADER_BLOCK + 1);

                    codejeu = (U8)((*adr) >> 4);

                    if (codejeu != CJ_LABYRINTHE)
                    //-------------------
                    {
                        AffBrickBlockColon(block, *ptc, x, y, z);
                    }
                }
                ptc++;
            }
        }
    }
}
/*--------------------------------------------------------------------------*/
// Affiche la brick sans calculer le Z-Buffer pour DrawOverBrick
void AffBrickBlockOnly(S32 block, S32 brick, S16 x, S16 y, S16 z) {
    U8 *adr;
    S32 numbrick;

    adr = GetAdrBlock(block);

    if (!BrickInsideBlock(adr, brick))
        return; //	cellule hors de son bloc: rien de defini a dessiner

    adr += HEADER_BLOCK;

    adr += (brick << 2); /* 4 Bytes to Jump	*/
    adr += 2;

    numbrick = ReadLE_U16(adr); /* & 32767 */

    if (numbrick AND numbrick != ForbidenBrick AND BrickInBank(numbrick)) {
        Map2Screen(x - StartXCube, y - StartYCube, z - StartZCube);

        // Same left cull as AffBrickBlock: a brick at -47..-25 still has
        // pixels on screen when the width is off the 24-px grid.
        if (XScreen >= -ISO_PX(47) - IsoSlack() AND XScreen < (S32)ModeDesiredX AND YScreen >= -ISO_PX(38) - IsoSlack() AND YScreen < (S32)ModeDesiredY) {
            if (IsoScale != ISO_SCALE_ONE)
                AffBrickIso(numbrick - 1, x - StartXCube, y - StartYCube, z - StartZCube);
            /* GpuScene: submit as a batched FBO quad; FALSE keeps AffGraph.
               s_swPlateBricks forces AffGraph for the Screen plate pass. */
            else if (s_swPlateBricks
                         OR !GpuRenderer_DrawBrick(numbrick - 1, XScreen, YScreen,
                                                   GpuRenderer_IsoWorldZO(x, y, z))) {
                AffGraph(numbrick - 1, XScreen, YScreen, BufferBrick);
            }
        }
    }
}

// Redessine uniquement les block n'ayant pas le code jeu Invisible
void AffGrilleLabyrinthe() {
    S32 block;
    U8 *ptc;
    U8 *adr;
    S16 z, y, x;
    U8 codejeu;

    PtrProjectPoint(0, 0, 0);
    XpOrgw = Xp;
    YpOrgw = Yp;

    ptc = BufCube;

    for (z = 0; z < SIZE_CUBE_Z; z++) {
        for (x = 0; x < SIZE_CUBE_X; x++) {
            for (y = 0; y < SIZE_CUBE_Y; y++) {
                block = *ptc++;

                if (block) {
                    block--;

                    adr = GetAdrBlock(block);
                    adr += (HEADER_BLOCK + 1);

                    codejeu = (U8)((*adr) >> 4);

                    if (codejeu != CJ_LABYRINTHE) {
                        AffBrickBlockOnly(block, *ptc, x, y, z);
                    }
                }
                ptc++;
            }
        }
    }
}

/* Rebuild the software room into Screen — the plate ReBlitOverActorBrick
   pastes front walls out of, and the buffer the 2D modals that shade through
   Screen (inventory wheel, behaviour panel) expect to find. Then clear Log so
   the present shows the FBO room through the overlay. Callers are under
   GpuRenderer_IsSceneInterior(): AFF_ALL builds it in place of mirroring Log
   (Cls left Log empty, so a mirror would hand the re-blit zeros), and the
   modals rebuild it on demand after shading through it. The plate pass forces
   AffGraph so no second FBO batch is submitted. */
void AffGrille_BuildScreenPlate(void) {
    s_swPlateBricks = 1;
    if (ModeLabyrinthe) {
        AffGrilleLabyrinthe();
    } else {
        AffGrille();
    }
    s_swPlateBricks = 0;

    CopyScreen(Log, Screen);
    memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
}

// Affiche un cube de block (3*3*3) autour du point passe (coordonnees world)
void AffOneBrick(S32 x, S32 y, S32 z) {
    S32 block;
    U8 *ptc;
    U8 *adr;
    S32 xmin, ymin, xmax, ymax;
    S16 xs, ys, zs;
    S16 zdeb;
    U8 codejeu;

    // Sentinel seeds for the min-accumulator below. Must be at least as large as
    // any ScreenXMin/YMin a drawn brick could produce, i.e. the framebuffer right
    // and bottom edges. At 640x480 these are the original 639/479; route through
    // ModeDesiredX/Y so wider builds catch bricks past x=640. See Phase 2 in
    // docs/WIDESCREEN.md.
    xmin = (S32)ModeDesiredX - 1;
    ymin = (S32)ModeDesiredY - 1;
    xmax = 0;
    ymax = 0;

    PtrProjectPoint(0, 0, 0);
    XpOrgw = Xp;
    YpOrgw = Yp;

    x /= SIZE_BRICK_XZ;
    y /= SIZE_BRICK_Y;
    z /= SIZE_BRICK_XZ;

    zdeb = (S16)(z - 1);
    if (zdeb < 0)
        zdeb = 0;

    for (zs = zdeb; zs <= z + 1; zs++) {
        for (xs = (S16)(x - 1); xs <= (S16)(x + 1); xs++) {
            ptc = GetAdrColonneCube(xs, zs);
            ptc += (y - 1) * 2;
            for (ys = (S16)(y - 1); ys <= (S16)(y + 1); ys++) {
                block = *ptc++;
                if (block) {
                    block--;

                    adr = GetAdrBlock(block);
                    adr += (HEADER_BLOCK + 1);

                    codejeu = (U8)((*adr) >> 4);

                    if (codejeu == CJ_LABYRINTHE) {
                        AffBrickBlockOnly(block, *ptc, xs, ys, zs);
                        if (ScreenXMin < xmin)
                            xmin = ScreenXMin;
                        if (ScreenXMax > xmax)
                            xmax = ScreenXMax;
                        if (ScreenYMin < ymin)
                            ymin = ScreenYMin;
                        if (ScreenYMax > ymax)
                            ymax = ScreenYMax;
                    }
                }
                ptc++;
            }
        }
    }

    SetClip(xmin, ymin, xmax, ymax);
    DrawRecover((x + 1) * SIZE_BRICK_XZ, y * SIZE_BRICK_Y, (z + 1) * SIZE_BRICK_XZ, 0, 0);
}

// Fin Labyrinthe

/*--------------------------------------------------------------------------*/

void IncrustGrm(T_ZONE *ptrz) {
    S32 numgrm, xo, yo, zo;
    U8 *pts, *ptd;
    S32 x, z;
    S32 dx, dy, dz;
    char tmpFilePath[ADELINE_MAX_PATH];

    numgrm = ptrz->Info0;

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, BKG_HQR_NAME);
    Load_HQR(tmpFilePath, Screen,
             BkgHeader.Grm_Start + GriHeader->My_Grm + numgrm);

    xo = ptrz->X0 / SIZE_BRICK_XZ;
    yo = ptrz->Y0 / SIZE_BRICK_Y;
    zo = ptrz->Z0 / SIZE_BRICK_XZ;

    pts = (U8 *)Screen;

    dx = *pts++;
    dy = *pts++;
    dz = *pts++;

    yo <<= 1; //	Cause S16
    dy <<= 1; //	Cause S16

    for (z = zo; z < zo + dz; z++) {
        for (x = xo; x < xo + dx; x++) {
            ptd = GetAdrColonneCube(x, z);
            ptd += yo;
            memcpy(ptd, pts, dy);
            pts += dy;
        }
    }

    FirstTime = AFF_ALL_FLIP;
}

/*--------------------------------------------------------------------------*/
void DesIncrustGrm(T_ZONE *ptrz) {
    U8 *pts, *ptd;
    U8 col[50]; //	1 Colonne decompressee
    S32 x, y, z, dy;
    S32 z0, z1, x0, x1;
    S32 y0, y1;

    x0 = ptrz->X0 / SIZE_BRICK_XZ;
    x1 = ptrz->X1 / SIZE_BRICK_XZ;

    y0 = ptrz->Y0 / SIZE_BRICK_Y;
    y1 = ptrz->Y1 / SIZE_BRICK_Y;

    z0 = ptrz->Z0 / SIZE_BRICK_XZ;
    z1 = ptrz->Z1 / SIZE_BRICK_XZ;

    y = y0 << 1; //	Cause S16

    dy = ((y1 - y0) + 1) << 1;

    /*-------------- Copy -------------------------*/
    for (z = z0; z <= z1; z++) {
        for (x = x0; x <= x1; x++) {
            pts = GetAdrColonneMap(x, z);
            DecompColonne(pts, col);

            ptd = GetAdrColonneCube(x, z);
            memcpy(ptd + y, col + y, dy);
        }
    }

    FirstTime = AFF_ALL_FLIP;
}

/*--------------------------------------------------------------------------*/
void RedrawGRMs(void) {
    S32 n;
    T_ZONE *ptrz = ListZone;

    for (n = 0; n < NbZones; n++, ptrz++) {
        switch (ptrz->Type) {
        case 3: // GRM
            if (ptrz->Info2) {
                IncrustGrm(ptrz);
            }
            break;
        }
    }
}
/*--------------------------------------------------------------------------*/

#include <stdio.h>

static S32 logical_shift_right_s32(S32 value, U32 bits) {
    return (S32)(((U32)value) >> bits);
}

static S32 arithmetic_shift_right_8(S32 value) {
    if (value >= 0) {
        return value >> 8;
    }

    return (S32)(-(((-(long long)value) + 255LL) >> 8));
}

U8 WorldColBrick(S32 xw, S32 yw, S32 zw) {
    XMap = logical_shift_right_s32(xw, 9);
    YMap = logical_shift_right_s32(yw, 8);
    ZMap = logical_shift_right_s32(zw, 9);

    if (XMap < 0 || XMap >= 64) {
        return 0;
    }

    int cubeIndex = (XMap * 50);

    if (YMap <= -1) {
        YMap = 0;
        return 1;
    } else if (YMap < 0 || YMap >= 25) {
        return 0;
    }

    cubeIndex += YMap * 2;

    if (ZMap < 0 || ZMap >= 64) {
        return 0;
    }

    cubeIndex += ZMap * 3200;

    U8 value = BufCube[cubeIndex];

    if (value == 0) {
        return BufCube[cubeIndex + 1];
    }

    U32 numBlock = value - 1;
    U8 *addr = GetAdrBlock(numBlock);
    addr += HEADER_BLOCK;
    addr += BufCube[cubeIndex + 1] * 4;

    return *addr;
}

//-------------------------------------------------------------------
U8 WorldColBrickFull(S32 xw, S32 yw, S32 zw, S32 ymax) {
    XMap = logical_shift_right_s32(xw, 9);
    YMap = arithmetic_shift_right_8(yw);
    ZMap = logical_shift_right_s32(zw, 9);

    if (XMap < 0 || XMap >= SIZE_CUBE_X)
        return 0;

    if (YMap <= -1) {
        return 1;
    }

    if (YMap >= SIZE_CUBE_Y)
        return 0;

    if (ZMap < 0 || ZMap >= SIZE_CUBE_Z)
        return 0;

    U32 colIdx = XMap * 50 + YMap * 2 + ZMap * 3200;

    U8 col = BufCube[colIdx];
    if (col == 0) {
        // eventuelle col transparente
        col = BufCube[colIdx + 1];

        // check full height
        U32 something = ((U32)(ymax + 255)) >> 8;
        S32 scanY = YMap;
        do {
            if (scanY >= SIZE_CUBE_Y - 1) {
                return col;
            }

            colIdx += 2;
            ++scanY;

            if (BufCube[colIdx] != 0 || BufCube[colIdx + 1] != 0) {
                return 1;
            }
            something--;
        } while (something != 0);

        return col;
    }

    S32 block = BufCube[colIdx] - 1;
    U8 *adr = GetAdrBlock(block);
    adr += HEADER_BLOCK;
    adr += BufCube[colIdx + 1] * 4; // 4 Bytes to Jump
    col = *adr;

    // check full height
    U32 something = ((U32)(ymax + 255)) >> 8;
    S32 scanY = YMap;
    do {
        if (scanY >= SIZE_CUBE_Y - 1) {
            return col;
        }

        colIdx += 2;
        ++scanY;

        if (BufCube[colIdx] != 0 || BufCube[colIdx + 1] != 0) {
            return 1;
        }
        something--;
    } while (something != 0);

    return col;
}

//-------------------------------------------------------------------
U8 WorldCodeBrick(S32 xw, S32 yw, S32 zw) {
    XMap = logical_shift_right_s32(xw, 9);

    U8 code = 0;

    if (yw > -1) {
        U8 *ptc = BufCube;

        YMap = logical_shift_right_s32(yw, 8);
        ZMap = logical_shift_right_s32(zw, 9);

        ptc += XMap * 50 + YMap * 2 + ZMap * 3200;

        U8 col = *ptc;
        if (col) {
            U8 *adr = GetAdrBlock(col - 1);
            adr += HEADER_BLOCK;
            code = *(adr + 1);
        }
    }
    return code;
}

//-------------------------------------------------------------------
U8 GetBlockBrick(S32 xw, S32 yw, S32 zw) {
    XMap = logical_shift_right_s32(xw, 9);
    YMap = logical_shift_right_s32(yw, 8);
    ZMap = logical_shift_right_s32(zw, 9);

    if (XMap < 0 || XMap >= 64) {
        return 0; // ovfw
    }

    if (YMap <= -1) {
        YMap = 0;
        return 1; // col_1
    }

    if (YMap < 0 || YMap >= 25) {
        return 0; // ovfw
    }

    if (ZMap < 0 || ZMap >= 64) {
        return 0; // ovfw
    }

    U32 offset = XMap * 50 + YMap * 2 + ZMap * 3200;
    U8 *ptc = BufCube + offset;

    return *ptc;
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
U8 GetWorldColBrickVisible(S32 x, S32 y, S32 z) {
    XMap = logical_shift_right_s32(x, 9);
    YMap = logical_shift_right_s32(y, 8);
    ZMap = logical_shift_right_s32(z, 9);

    if (XMap >= 0 && XMap < 64) {
        if (YMap <= -1) {
            YMap = 0;
            return 1;
        }
        if (YMap >= 0 && YMap < 25 && ZMap >= 0 && ZMap < 64) {
            U8 *ptc = 3200 * ZMap + 50 * XMap + BufCube + 2 * YMap;

            if (*ptc != 0) {
                U8 block = (*ptc++) - 1;
                U8 *adr = GetAdrBlock(block);
                adr += HEADER_BLOCK;
                adr += (*ptc) << 2; /* 4 Bytes to Jump	*/
                return *adr;
            }
        }
    }

    return 0;
}

//-------------------------------------------------------------------
void DecompColonne(U8 *pts, U8 *ptd) {
    U8 *dstData = ptd;
    U8 count = 0;
    U8 *srcData = pts;

    // Get Nb Entity
    U8 nbEntity = *srcData;
    srcData++;

    // For Every Entity
    do {
        // NewEntity:
        while (1) {
            U8 opCode = 0;
            while (1) {
                opCode = *srcData++;
                count = (opCode & 0x3F) + 1;
                // Incrust?
                if (opCode & 0xC0) {
                    break;
                }
                // Incrust ( Full off Nothing )
                opCode = 0;
                while (count) {
                    dstData[0] = 0;
                    dstData[1] = 0;
                    dstData += 2;
                    --count;
                }
                --nbEntity;
                if (!nbEntity) {
                    return;
                }
            }
            // Diff brick ?
            if (opCode & 0x40) {
                break;
            }
            U8 numBlock = srcData[0];
            U8 posBlock = srcData[1];
            srcData += 2;
            while (count) {
                dstData[0] = numBlock;
                dstData[1] = posBlock;
                dstData += 2;
                --count;
            }
            if (!--nbEntity) {
                return;
            }
        }
        while (count) {
            dstData[0] = srcData[0];
            dstData[1] = srcData[1];
            srcData += 2;
            dstData += 2;
            --count;
        }
        --nbEntity;
    } while (nbEntity);
}

//-------------------------------------------------------------------
// Map a brick's (x, y, z) world position onto the screen. The 24/12/15
// factors are the isometric step geometry: each grid step shifts the
// brick 24 px horizontally / 12 px vertically (the 2:1 iso tile shape),
// and each vertical world unit shifts -15 px screen-down. The constant
// offset places brick (0, 0, 0) on screen — historically at (288, 226)
// at the default 640×480, which is the framebuffer centre minus a
// (32, 14) shim from the iso grid's geometry (not a derivable formula;
// the shim is where the retail content expects the iso grid origin to
// land relative to the projection centre at SetIsoProjection's
// 320-9 = 311). Derive both axes from the framebuffer dimensions so the
// iso grid stays centred at any render-space size; at 640×480 this is
// the original (288, 226). See docs/WIDESCREEN.md Phase 2.
void Map2Screen(S32 x, S32 y, S32 z) {
    /* PLUS THE INTERIOR FOLLOW'S PAN (FOLLOWCAM.H). A brick is not projected, it is blitted on this
       24/12/15 lattice, so the whole-pixel shift the follow gives the projection centre has to be
       added here too, or the hero and every sprite would slide across a grid that stood still. It is
       the shift the centre carries now, so the two cannot differ, and it is zero with the follow off. */
    S32 panX, panY;

    FollowCamIsoPan(&panX, &panY);

    /* Times the interior view's scale (ISOVIEW.H), about the shim: the original
       at ISO_SCALE_ONE. AffBrickIso places the brick's pixels from the same
       origin, so a scaled brick lands on this corner. */
    XScreen = ISO_PX(24 * (x - z)) + ((S32)ModeDesiredX / 2 - 32) + panX;
    YScreen = ISO_PX(12 * (z + x) - 15 * y) + ((S32)ModeDesiredY / 2 - 14) + panY;
    Projrec_Map2Screen(x, y, z, XScreen, YScreen);
}

//-------------------------------------------------------------------
U8 *GetAdrBlock(S32 numblock) {
    return TabBlock + ReadLE_U32(TabBlock + numblock * 4);
}
