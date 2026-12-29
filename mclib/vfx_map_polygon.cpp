#include"vfx.h"

//extern enum { CPU_UNKNOWN, CPU_PENTIUM, CPU_MMX, CPU_KATMAI } Processor;

extern char AlphaTable[];
static unsigned int SourceWidth,tWidth,tHeight,DestWidth;			// Used for code optimizing



//
//
// Draws a status bar





//
//
// Draws a sprite - any colors marked 255 will be drawn transparent
//
//
//
long DrawTransparent( PANE *pane, WINDOW *texture, int X, int Y, int Width, int Height )
{
	DestWidth = pane->window->x_max+1;

	long paneX0 = (pane->x0 < 0) ? 0 : pane->x0;
	long paneY0 = (pane->y0 < 0) ? 0 : pane->y0;
	long paneX1 = (pane->x1 >= (long)DestWidth) ? pane->window->x_max : pane->x1;
	long paneY1 = (pane->y1 >= (pane->window->y_max+1)) ? pane->window->y_max : pane->y1;

	X+=paneX0;
	Y+=paneY0;
	
	if ( ( X >= paneX1 ) ||
		 ( Y >= paneY1 ) ||
		 ( X <= (paneX0 - Width)) ||
		 ( Y <= (paneY0 - Height)))
		return(1);

	UBYTE* SourcePointer = texture->buffer;
	
	if( X<paneX0 )
	{
		Width-=paneX0-X;
		SourcePointer+=paneX0-X;
		X=paneX0;
	}

	if( Y<paneY0 )
	{
		Height-=paneY0-Y;
		SourcePointer+=(paneY0-Y)*(texture->x_max+1);
		Y=paneY0;
	}
		
	if( X+Width > (paneX1+1) )
		Width= paneX1+1-X;

	if( Y+Height > (paneY1+1) )
		Height= paneY1+1-Y;


	SourceWidth=texture->x_max+1;
	tWidth=Width;
	tHeight=Height;

	return 0;
}



