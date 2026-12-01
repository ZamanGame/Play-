#pragma once

#include <list>
#include <unordered_map>
#include <algorithm>
#include "GSHandler.h"
#include "GsCachedArea.h"

#define TEX0_CLUTINFO_MASK (~0xFFFFFFE000000000ULL)

template <typename TextureHandleType>
class CGsTextureCache
{
public:
	class CTexture
	{
	public:
		void Reset()
		{
			m_live = false;
			m_textureHandle = TextureHandleType();
			m_cachedArea.ClearDirtyPages();
		}

		uint64 m_tex0 = 0;
		bool m_live = false;
		CGsCachedArea m_cachedArea;

		//Platform specific
		TextureHandleType m_textureHandle;
	};

	enum
	{
		MAX_TEXTURE_CACHE = 256,
	};

	CGsTextureCache()
	{
		for(unsigned int i = 0; i < MAX_TEXTURE_CACHE; i++)
		{
			m_textureCache.push_back(std::make_shared<CTexture>());
		}
	}

	CTexture* Search(const CGSHandler::TEX0& tex0)
	{
		//Same result as the old front-to-back scan: at most one live entry has a given masked TEX0 (Insert only follows a miss),
		//so the index finds that entry directly and it moves to the front exactly like before (splice keeps the node, no allocation, no refcount traffic).
		uint64 maskedTex0 = static_cast<uint64>(tex0) & TEX0_CLUTINFO_MASK;
		auto indexIterator = m_index.find(maskedTex0);
		if(indexIterator == m_index.end()) return nullptr;
		auto textureIterator = indexIterator->second;
		if(textureIterator != m_textureCache.begin())
		{
			m_textureCache.splice(m_textureCache.begin(), m_textureCache, textureIterator);
		}
		return textureIterator->get();
	}

	void Insert(const CGSHandler::TEX0& tex0, TextureHandleType textureHandle)
	{
		auto texture = *m_textureCache.rbegin();
		if(texture->m_live)
		{
			auto oldIterator = m_index.find(texture->m_tex0);
			if(oldIterator != m_index.end() && oldIterator->second->get() == texture.get()) m_index.erase(oldIterator);
		}
		texture->Reset();

		// DBZ Budokai Tenkaichi 2 and 3 use invalid (empty) buffer sizes.
		// Account for that, by assuming image width.
		uint32 bufSize = tex0.GetBufWidth();
		if(bufSize == 0)
		{
			bufSize = std::min<uint32>(tex0.GetWidth(), CGSHandler::TEX0_MAX_TEXTURE_SIZE);
		}
		uint32 texHeight = std::min<uint32>(tex0.GetHeight(), CGSHandler::TEX0_MAX_TEXTURE_SIZE);

		texture->m_cachedArea.SetArea(tex0.nPsm, tex0.GetBufPtr(), bufSize, texHeight);

		texture->m_tex0 = static_cast<uint64>(tex0) & TEX0_CLUTINFO_MASK;
		texture->m_textureHandle = std::move(textureHandle);
		texture->m_live = true;

		m_textureCache.pop_back();
		m_textureCache.push_front(texture);
		m_index[texture->m_tex0] = m_textureCache.begin();
	}

	void InvalidateRange(uint32 start, uint32 size)
	{
		std::for_each(std::begin(m_textureCache), std::end(m_textureCache),
		              [start, size](TexturePtr& texture) { if(texture->m_live) { texture->m_cachedArea.Invalidate(start, size); } });
	}

	void Flush()
	{
		std::for_each(std::begin(m_textureCache), std::end(m_textureCache),
		              [](TexturePtr& texture) { texture->Reset(); });
		m_index.clear();
	}

private:
	typedef std::shared_ptr<CTexture> TexturePtr;
	typedef std::list<TexturePtr> TextureList;

	TextureList m_textureCache;
	std::unordered_map<uint64, typename TextureList::iterator> m_index;	//masked TEX0 -> live entry
};
