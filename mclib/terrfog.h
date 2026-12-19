// SPDX-License-Identifier: GPL-3.0-only
// Fog of war shading of the terrain (M4 G9). The game (code/coop/fog.*)
// owns the explored and visible state and fills a brightness per terrain
// vertex; the terrain and object drawing only reads it. Off (shade NULL)
// on every map without fog of war, so nothing changes there.
#ifndef TERRFOG_H
#define TERRFOG_H


namespace TerrainFog {

// brightness per vertex, index x + y * side (Terrain::realVerticesMapSide,
// the same numbering as Vertex::vertexNum); 255 seen now, lower explored,
// 0 never explored. NULL: no fog of war.
extern const unsigned char* shade;
extern long side;

inline bool Hidden (long vertexNum) {
	return shade && (vertexNum >= 0) && (vertexNum < side * side) && (shade[vertexNum] == 0);
}

// a vertex colour (ARGB) darkened by the fog at that vertex; alpha kept
inline unsigned int Apply (long vertexNum, unsigned int argb) {
	if (!shade || (vertexNum < 0) || (vertexNum >= side * side))
		return argb;
	const unsigned int s = shade[vertexNum];
	if (s == 255)
		return argb;
	const unsigned int r = (((argb >> 16) & 0xff) * s) / 255;
	const unsigned int g = (((argb >> 8) & 0xff) * s) / 255;
	const unsigned int b = ((argb & 0xff) * s) / 255;
	return (argb & 0xff000000) | (r << 16) | (g << 8) | b;
}

} // namespace TerrainFog

#endif
