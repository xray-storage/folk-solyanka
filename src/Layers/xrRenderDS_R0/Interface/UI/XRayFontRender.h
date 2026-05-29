#pragma once
class CDS0_FontRender:public IFontRender
{
public:
	CDS0_FontRender();
	~CDS0_FontRender();
	virtual void Initialize(LPCSTR cShader, LPCSTR cTexture) ;
	virtual void OnRender(CGameFont &owner) ;

private:
};
