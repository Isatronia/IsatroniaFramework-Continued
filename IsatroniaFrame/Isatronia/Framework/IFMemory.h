#pragma once
#include <concepts>
#include <type_traits>
#include <vector>
#include <mutex>
#include <memory>
#include <shared_mutex>
#include <unordered_map>
#include <algorithm>
#include <ranges>
#include <typeindex>
#include <typeinfo>
#include <filesystem>
#include "Resource.h"
#include "Utils.h"

namespace Isatronia::Framework
{
	//------------------------------------------------------------------------------
	// Concept - ClassEntity
	//------------------------------------------------------------------------------
	template<typename T>
	concept ClassEntity =
		std::is_class_v<T> &&
		requires{T(); new T(); }&&
		requires( T t, size_t id )
	{
		{ t.initialize() } -> std::same_as<void>;
		{ t.finalize() } -> std::same_as<void>;
		{ t.setId(id) } -> std::same_as<void>;
	};
	//------------------------------------------------------------------------------
	// Pre - Declearation
	//------------------------------------------------------------------------------
	class IFMemoryCore;

	template<ClassEntity T>
	class IFResourceManager;
	//------------------------------------------------------------------------------
	// Observer Pointer
	//------------------------------------------------------------------------------
	template <typename T>
	class ObserverPtr
	{
	private:
		T* ptr; // 封装原始指针，仅用于访问
		bool mIsValid;

	public:
		// 允许从原始指针、智能指针或其他 ObserverPtr 构造, 默认构造一个nullptr的对象
		//ObserverPtr() : ptr(nullptr) {};
		//explicit ObserverPtr(T* p = nullptr);
		explicit ObserverPtr(T* p = nullptr);
		explicit ObserverPtr(const std::shared_ptr<T>& sp);
		explicit ObserverPtr(const std::unique_ptr<T>& up);

		// 允许拷贝构造和赋值
		ObserverPtr(const ObserverPtr<T>&);
		ObserverPtr(const ObserverPtr<T>&& _P) noexcept;
		ObserverPtr<T>& operator=(const ObserverPtr<T>&);

		// 提供指针访问语义
		T* operator->() const;
		T& operator*() const;
		bool operator==(const ObserverPtr<T>)const;

		// 显式获取原始指针（可选）
		T* get() const;
		T& obj() const;
		// 禁止任何释放内存的操作
		// 不提供 release()、reset() 或析构函数中的 delete 操作

		void valid();
		void expire();
		bool isValid();
	};
	/*template<typename T>
	bool operator==(const ObserverPtr<T>, const ObserverPtr<T>) { return lhs.isValid() && rhs.isValid() && lhs.ptr == rhs.ptr; };*/
	//------------------------------------------------------------------------------
	// Set alias
	//------------------------------------------------------------------------------
	template<typename T>
	using obs_ptr = ObserverPtr<T>;
	//------------------------------------------------------------------------------
	// Resource Loader
	//------------------------------------------------------------------------------
	template <ClassEntity T>
	class ResourceLoader
	{
	public:
		virtual std::pair<size_t, T&> load(std::filesystem::path path) = 0;
	};
	//------------------------------------------------------------------------------
	// Memoryblock
	//------------------------------------------------------------------------------
	template <ClassEntity T>
	class MemoryBlock
	{
	public:
		MemoryBlock(size_t initNum);
		MemoryBlock();
		virtual ~MemoryBlock();

		ObserverPtr<T> getResourceById(size_t);
		size_t allocResource();
		void releaseResource(size_t id) noexcept;

		void resize(size_t size = -1);
		void reorder();
		void clear();

		ObserverPtr<T> operator[](size_t index);
	private:
		std::vector<T> mMemoryBlock;
		std::unordered_map<size_t, __int32> mIndexMapper;
		std::vector<size_t> mFreeIds;
		std::vector<__int32> mFreeIndexs;
		size_t mNextId;
		size_t mCapacity;

		// 读写锁
		mutable std::shared_mutex mAccessMutex;
	};
	//------------------------------------------------------------------------------
	// Resource Factory
	//------------------------------------------------------------------------------
	template <ClassEntity T>
	class IFResourceFactory
	{
	public:
		static IFResourceFactory<T>& getInstance()
		{
			static IFResourceFactory<T> instance;
			return instance;
		}

		void setLoader(std::unique_ptr<ResourceLoader<T>>&& loader) { mLoader = std::move(loader); };
		bool isReadyToLoad() { return ( nullptr != mLoader ); };
		std::pair<size_t, T&> load(std::filesystem::path path);
		ObserverPtr<T> get(size_t id);
		void release(size_t id);
		void resize(size_t size);
		size_t alloc();
		void clear();
	protected:
		IFResourceFactory() :mResources(MemoryBlock<T>()), mLoader(nullptr) {};
		IFResourceFactory(std::unique_ptr<ResourceLoader<T>> loader, size_t initSize) :mResources(MemoryBlock<T>(initSize)), mLoader(std::move(loader)) {};
	private:
		MemoryBlock<T> mResources;
		std::unique_ptr<ResourceLoader<T>> mLoader;

		//friend IFMemoryCore;
		//friend IFResourceManager;
	};
	//------------------------------------------------------------------------------
	// IF Memory Core
	//------------------------------------------------------------------------------
	class IFMemoryCore
	{
	public:
		static IFMemoryCore& getInstance()
		{
			static IFMemoryCore instance;
			return instance;
		}

		template<typename T>
		void registerFactory(std::unique_ptr<ResourceLoader<T>> loader, size_t initSize);

		template<typename T>
		IFResourceFactory<T>& getFactory();

		IFMemoryCore(const IFMemoryCore&) = delete;
		void operator=(const IFMemoryCore&) = delete;

	private:
		IFMemoryCore() = default;

		struct FactoryBase
		{
			virtual ~FactoryBase() = default;
		};
		template<typename T>
		struct FactoryWrapper : FactoryBase
		{
			IFResourceFactory<T>& factory = IFResourceFactory<T>::getInstance();
			FactoryWrapper(std::unique_ptr<ResourceLoader<T>> loader, size_t initSize = 255) { factory.clear(); factory.setLoader(std::move(loader)); factory.resize(initSize); };
		};

		std::unordered_map<std::type_index, std::unique_ptr<FactoryBase>> mFactories;
		std::shared_mutex mAccessMutex;
	};
	//------------------------------------------------------------------------------
	// Resource Manager -- Static for All -- User Interface
	//------------------------------------------------------------------------------
	template<ClassEntity T>
	class IFResourceManager
	{
	public:
		static void initialize(std::unique_ptr<ResourceLoader<T>> loader = nullptr,
			size_t initSize = 128)
		{
			IFMemoryCore::getInstance().registerFactory<T>(
				std::move(loader), initSize);
		}

		static void finalize()
		{
			getFactory().clear();
			return;
		}

		static IFResourceFactory<T>& getFactory()
		{
			return IFMemoryCore::getInstance().getFactory<T>();
		}

		static std::pair<size_t, T&> load(std::filesystem::path path)
		{
			return getFactory().load(path);
		}
		static ObserverPtr<T> get(size_t id)
		{
			return getFactory().get(id);
		}

		static void release(size_t id)
		{
			getFactory().release(id);
			return;
		}

		static size_t alloc()
		{
			return	getFactory().alloc();
		}

		static void setLoader(std::unique_ptr<ResourceLoader<T>> loader)
		{
			getFactory().setLoader(std::move(loader));
			return;
		}

		static void clear()
		{
			getFactory().clear();
			return;
		}

		static bool isReadyToLoad()
		{
			return getFactory().isReadyToLoad();
		}
	};

	//------------------------------------------------------------------------------
	//------------------------------------------------------------------------------
	//------------------------------------------------------------------------------
	//	代码实现
	//------------------------------------------------------------------------------

	//------------------------------------------------------------------------------
	// ObserverPtr
	//------------------------------------------------------------------------------

	// 允许从原始指针、智能指针或其他 ObserverPtr 构造
	/*template<typename T>
	inline ObserverPtr<T>::ObserverPtr(T* p)
	{
		ptr = p;
		if ( nullptr != ptr )
		{
			mIsValid = true;
			return;
		}
		mIsValid = false;
		return;
	}*/
	template<typename T>
	inline ObserverPtr<T>::ObserverPtr(T* p)
	{
		ptr = p;
		if ( nullptr != ptr )
		{
			mIsValid = true;
			return;
		}
		mIsValid = false;
		return;
	}
	template<typename T>
	inline ObserverPtr<T>::ObserverPtr(const std::shared_ptr<T>& sp) : ptr(sp.get()), mIsValid(true)
	{
		return;
	}
	template<typename T>
	inline ObserverPtr<T>::ObserverPtr(const std::unique_ptr<T>& up) : ptr(up.get()), mIsValid(true)
	{
		return;
	}

	template<typename T>
	inline ObserverPtr<T>::ObserverPtr(const ObserverPtr<T>&& _P) noexcept
	{
		ptr = _P.ptr;
		mIsValid = _P.mIsValid;
		return;
	}

	template<typename T>
	inline ObserverPtr<T>::ObserverPtr(const ObserverPtr<T>& _P)
	{
		ptr = _P.ptr;
		mIsValid = _P.mIsValid;
	}

	template<typename T>
	inline ObserverPtr<T>& ObserverPtr<T>::operator=(const ObserverPtr<T>& _P)
	{
		// TODO: insert return statement here
		ptr = _P.ptr;
		mIsValid = _P.mIsValid;
		return *this;
	}

	// 提供指针访问语义
	template<typename T>
	inline T* ObserverPtr<T>::operator->() const
	{
		if ( mIsValid )
			return ptr;
		else
			return nullptr;
	}
	template<typename T>
	inline T& ObserverPtr<T>::operator*() const
	{
		if ( !mIsValid )
		{
			throw std::runtime_error("ObserverPtr null pointer Exception");
		}
		return *ptr;
	}

	template<typename T>
	inline bool ObserverPtr<T>::operator==(const ObserverPtr<T> _P)const
	{
		return ptr == _P.ptr;
	}

	// 显式获取原始指针（可选）
	template<typename T>
	inline T* ObserverPtr<T>::get() const
	{
		if ( mIsValid )
		{
			return ptr;
		}
		else
		{
			return nullptr;
		}
	}

	template<typename T>
	inline T& ObserverPtr<T>::obj() const
	{
		if ( nullptr == ptr || !mIsValid )
		{
			throw std::runtime_error("Trying access a nullptr");
		}
		return *ptr;
	}

	template<typename T>
	inline void ObserverPtr<T>::valid()
	{
		mIsValid = true;
		return;
	}

	template<typename T>
	inline void ObserverPtr<T>::expire()
	{
		mIsValid = false;
		return;
	}

	template<typename T>
	inline bool ObserverPtr<T>::isValid()
	{
		return this->mIsValid;
	}

	//------------------------------------------------------------------------------
	// MemoryBlock
	//------------------------------------------------------------------------------

	template<ClassEntity T>
	inline MemoryBlock<T>::MemoryBlock(size_t initNum)
	{
		mMemoryBlock = std::vector<T>(initNum);
		mIndexMapper = std::unordered_map<size_t, __int32>();
		mFreeIndexs = std::vector<__int32>();
		mFreeIds = std::vector<size_t>();
		mCapacity = initNum;
		mNextId = 1;

		std::ranges::copy(std::ranges::views::iota(1, static_cast<__int32>( initNum + 1 ))
			| std::ranges::views::reverse, std::back_inserter(mFreeIndexs));
		return;
	}

	template<ClassEntity T>
	MemoryBlock<T>::MemoryBlock() : MemoryBlock<T>::MemoryBlock(256)
	{
		return;
	}

	template<ClassEntity T>
	MemoryBlock<T>::~MemoryBlock()
	{
		return;
	}

	template<ClassEntity T>
	ObserverPtr<T> MemoryBlock<T>::getResourceById(size_t id)
	{
		return this->operator[](id);
	}

	template<ClassEntity T>
	size_t MemoryBlock<T>::allocResource()
	{
		std::unique_lock<std::shared_mutex> lock(mAccessMutex);
		size_t CurrentId = 0;
		if ( mFreeIndexs.size() )
		{
			if ( mFreeIds.size() )
			{
				CurrentId = mFreeIds.back();
				mFreeIds.pop_back();
			}
			else
			{
				CurrentId = mNextId++;
			}
			mIndexMapper.insert({ CurrentId, mFreeIndexs.back() });
			mMemoryBlock[mFreeIndexs.back()].initialize();
			mMemoryBlock[mFreeIndexs.back()].setId(CurrentId);
			mFreeIndexs.pop_back();
			return CurrentId;
		}
		else
		{
			CurrentId = mNextId++;
			mMemoryBlock.emplace_back(T());
			mMemoryBlock.back().initialize();
			mMemoryBlock.back().setId(CurrentId);
			mIndexMapper.insert({ CurrentId, mMemoryBlock.size() - 1 });
		}
		return CurrentId;
	}

	template<ClassEntity T>
	void MemoryBlock<T>::releaseResource(size_t id) noexcept
	{
		std::unique_lock<std::shared_mutex> lock(mAccessMutex);
		auto it = mIndexMapper.find(id);
		if ( mIndexMapper.end() == it )return;
		mMemoryBlock[it->second].finalize();
		mFreeIds.push_back(it->first);
		mFreeIndexs.push_back(it->second);
		mIndexMapper.erase(it);
		return;
	}

	template<ClassEntity T>
	void MemoryBlock<T>::resize(size_t size)
	{
		reorder();
		std::unique_lock<std::shared_mutex> lock(mAccessMutex);
		if ( size < mIndexMapper.size() )
		{
			throw std::invalid_argument("New capacity cannot be less than active element count.");
		}

		if ( size > mCapacity )
		{
			mMemoryBlock.reserve(size);
			for ( size_t i = mCapacity; i < size; ++i )
			{
				mFreeIndexs.push_back(static_cast<__int32>( i ));
			}
		}
		else
		{
			if ( size < mCapacity )
			{
				size_t maxUsedIndex = 0;
				for ( const auto& [id, index] : mIndexMapper )
				{
					if ( index > size )
					{
						throw std::runtime_error("Cannot shrink: active elements exist beyond new capacity.");
					}
					maxUsedIndex = max(static_cast<size_t>( index ), maxUsedIndex);
				}
				mFreeIndexs.erase(
					std::remove_if(mFreeIndexs.begin(), mFreeIndexs.end(),
						[size] (__int32 idx) { return idx >= size; }),
					mFreeIndexs.end()
				);
				mCapacity = size;
			}
		}
		return;
	}

	template<ClassEntity T>
	void MemoryBlock<T>::reorder()
	{
		std::unique_lock<std::shared_mutex> lock(mAccessMutex);
		std::vector<T> newMemoryBlock;
		std::unordered_map<size_t, __int32> newIndexMapper;

		newMemoryBlock.reserve(mCapacity);
		for ( const auto& [id, old_idx] : mIndexMapper )
		{
			newIndexMapper[id] = static_cast<__int32>( newMemoryBlock.size() );
			newMemoryBlock.emplace_back(std::move(mMemoryBlock[old_idx]));
		}

		mMemoryBlock = std::move(newMemoryBlock);
		mIndexMapper = std::move(newIndexMapper);
		std::vector<__int32>().swap(mFreeIndexs);
		return;
	}

	template<ClassEntity T>
	ObserverPtr<T> MemoryBlock<T>::operator[](size_t id)
	{
		std::shared_lock<std::shared_mutex> lock(mAccessMutex);
		auto it = mIndexMapper.find(id);
		if ( mIndexMapper.end() == it )return ObserverPtr<T>(nullptr);
		return ObserverPtr<T>(&mMemoryBlock[it->second]);
	}

	template<ClassEntity T>
	void MemoryBlock<T>::clear()
	{
		std::unique_lock<std::shared_mutex> lock(mAccessMutex);
		for ( const auto& [id, index] : mIndexMapper )
		{
			mMemoryBlock[index].finalize();
		}

		std::vector<T>(mCapacity).swap(mMemoryBlock);
		std::unordered_map<size_t, __int32>().swap(mIndexMapper);
		std::vector<__int32>().swap(mFreeIndexs);
		std::vector<size_t>().swap(mFreeIds);
		mNextId = 1;
		std::ranges::copy(std::ranges::views::iota(0, static_cast<__int32>( mCapacity ))
			| std::ranges::views::reverse, std::back_inserter(mFreeIndexs));
		return;
	}

	//------------------------------------------------------------------------------
	// IFResourceFactory
	//------------------------------------------------------------------------------

	template<ClassEntity T>
	inline std::pair<size_t, T&> IFResourceFactory<T>::load(std::filesystem::path path)
	{
		// TODO: insert return statement here
		return mLoader->load(path);
	}

	template<ClassEntity T>
	inline ObserverPtr<T> IFResourceFactory<T>::get(size_t id)
	{
		// TODO: insert return statement here
		return mResources.getResourceById(id);
	}

	//------------------------------------------------------------------------------
	// IFMemoryCore
	//------------------------------------------------------------------------------

	template<typename T>
	inline void IFMemoryCore::registerFactory(std::unique_ptr<ResourceLoader<T>> loader, size_t initSize)
	{
		std::unique_lock<std::shared_mutex> lock(mAccessMutex);
		std::type_index type = std::type_index(typeid( T ));
		if ( !mFactories.contains(type) )
			mFactories[type] = std::make_unique<FactoryWrapper<T>>(std::move(loader), initSize);
	}

	template<typename T>
	inline IFResourceFactory<T>& IFMemoryCore::getFactory()
	{
		// TODO: insert return statement here
		std::shared_lock<std::shared_mutex> lock(mAccessMutex);
		std::type_index type = std::type_index(typeid( T ));
		auto it = mFactories.find(type);
		if ( mFactories.end() == it )
		{
			throw std::runtime_error("Factory not registered");
		}
		return static_cast<FactoryWrapper<T>*>( it->second.get() )->factory;
	}
	template<ClassEntity T>
	inline size_t IFResourceFactory<T>::alloc()
	{
		return mResources.allocResource();
	}
	template<ClassEntity T>
	inline void IFResourceFactory<T>::clear()
	{
		mResources.clear();
		return;
	}
	template<ClassEntity T>
	inline void IFResourceFactory<T>::release(size_t id)
	{
		mResources.releaseResource(id);
	}
	template<ClassEntity T>
	inline void IFResourceFactory<T>::resize(size_t size)
	{
		mResources.resize(size);
	}
}
