#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;

// This allocator just uses malloc and free.
class VStdAllocator
{
public:
	void*	Alloc(unsigned long size);
	void	Free(void *ptr);
};
extern VStdAllocator g_StdAllocator;



// Use these to allocate classes through VAllocator.
// Allocating arrays of classes is not supported.

// Used internally.. just makes sure we call the right operator new.
class DummyAllocatorHelper
{
public:
	int x;
};

inline void* operator new(std::size_t size, void *ptr, DummyAllocatorHelper *asdf)
{
	asdf=asdf;	// compiler warning.
	size=size;
	return ptr;
}

inline void operator delete(void *ptrToDelete, void *ptr, DummyAllocatorHelper *asdf)
{
	asdf=asdf;	// compiler warning.
	ptr=ptr;
	ptrToDelete=ptrToDelete;
}

// Use these to manually construct and destruct lists of objects.
template<class T>
inline void VAllocator_CallConstructors(T *pObjects, int count=1)
{
	for(int i=0; i < count; i++)
		new(&pObjects[i], (DummyAllocatorHelper*)0) T;
}

template<class T>
inline void VAllocator_CallDestructors(T *pObjects, int count)
{
	for(int i=0; i < count; i++)
		pObjects[i].~T();
}
