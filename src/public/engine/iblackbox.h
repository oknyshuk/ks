#pragma once

import std;


struct CBlackBoxRecord
{
	CBlackBoxRecord( const char *new_message );

	operator const char *() const;

	double m_time;
	std::string m_message;
};

class IBlackBox 
{
public:
	IBlackBox();
	~IBlackBox();
	IBlackBox( const IBlackBox & ) = delete;
	IBlackBox &operator=( const IBlackBox & ) = delete;

	void Record(int type, const char *fmt);
	void SetLimit(int type, unsigned int count);
	const char *Get(int type, unsigned int index);
	int Count(int type);
	void Flush(int type);

	const char *GetTypeName(int type);
	int GetTypeCount();

	enum Types {
		VCD,
		WAV,
		BOT,
		TYPE_COUNT
	};

public:
	bool ValidType(int type) { return (type >= 0 && type < TYPE_COUNT); };

	std::deque< CBlackBoxRecord > m_records[TYPE_COUNT];	// oldest first
	unsigned int m_record_limits[TYPE_COUNT];
};
