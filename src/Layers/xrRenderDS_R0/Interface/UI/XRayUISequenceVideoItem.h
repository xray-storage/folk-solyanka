#pragma once
class IUISequnceVideoItem;

class CDS0_UISequenceVideoItem : public IUISequenceVideoItem
{
public:
	CDS0_UISequenceVideoItem();
	virtual ~CDS0_UISequenceVideoItem() { ; }
//  	virtual void Copy(CDS0_UISequenceVideoItem &_in);
 
	virtual void Copy(IUISequenceVideoItem& _in);
 
	virtual bool HasTexture();
	virtual void CaptureTexture();
	virtual void ResetTexture();
	virtual bool video_IsPlaying();
	virtual void video_Sync(u32 _time);
	virtual void video_Play(bool looped, u32 _time = 0xFFFFFFFF);
	virtual void video_Stop() ;
	virtual LPCSTR get_texture_name() { return "texture_name"; };
};
