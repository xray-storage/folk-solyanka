#ifndef __XR_OBJECT_LIST_H__
#define __XR_OBJECT_LIST_H__

// refs
class	ENGINE_API	CObject;
class	NET_Packet	;

class	ENGINE_API 				CObjectList
{
private:
	// data
 	CObject*					map_NETID[0xffff];

private:
 	typedef xr_vector<CObject*>	Objects;
	typedef xr_deque<CObject*> Objects_Deqae;

private:
	Objects						destroy_queue;
public:
 	Objects						objects_active; // Базовое представление
  	Objects						objects_npc;
 

	Objects						objects_sleeping;
private:
 	u32							m_owner_thread_id;

public:
	// новые регистрации
	typedef fastdelegate::FastDelegate0<void>	RELCASE_CALLBACK_CLASS;
	struct SRelcaseClassPair
	{
		int*					m_ID;
		RELCASE_CALLBACK_CLASS	m_Callback;
		SRelcaseClassPair(int* id, RELCASE_CALLBACK_CLASS cb):m_ID(id),m_Callback(cb){}
						bool	operator==			(RELCASE_CALLBACK_CLASS cb) {return m_Callback == cb;}
	};
	typedef xr_vector<SRelcaseClassPair>			RELCASE_CALLBACK_CLASS_VEC;
	RELCASE_CALLBACK_CLASS_VEC						m_relcase_callbacks_classes;

	void						relcase_class_register(RELCASE_CALLBACK_CLASS, int*);
	void						relcase_class_unregister(int*);

	// Старые вызова (может пригодятся !)
	typedef fastdelegate::FastDelegate1<CObject*>	RELCASE_CALLBACK;
	struct SRelcasePair
	{
		int* m_ID;
		RELCASE_CALLBACK		m_Callback;
		SRelcasePair(int* id, RELCASE_CALLBACK cb) :m_ID(id), m_Callback(cb) {}
		bool	operator==			(RELCASE_CALLBACK cb) { return m_Callback == cb; }
	};
	typedef xr_vector<SRelcasePair>					RELCASE_CALLBACK_VEC;
	RELCASE_CALLBACK_VEC							m_relcase_callbacks;

	void						relcase_register	(RELCASE_CALLBACK,int*);
	void						relcase_unregister	(int*);

public:
	bool						hasServer;

	// methods
								CObjectList			( );
								~CObjectList		( );

	CObject*					FindObjectByName	( shared_str	name	);
	CObject*					FindObjectByName	( LPCSTR		name	);
	CObject*					FindObjectByCLS_ID	( CLASS_ID		cls		);

	void						Load				( );
	void						Unload				( );

	// Create Destroy
	CObject*					Create				( LPCSTR		name	);
	bool						UnregisterFromList	( Objects& OList, CObject * O);
	void						DestroyCObject		( CObject*		O		);

	// GameUpdaters - Deleters
 	void						SingleUpdate		( CObject*		O);
	void						SingleUpdateClient	(CObject* O);


	void						Update				( bool bForce );
	void						DestroyRelcase();

	// Registration
	void						net_Register		( CObject*		O		);
	void						net_Unregister		( CObject*		O		);
 
	// Exports 
	void						net_ExportList			( NET_Packet*	P);	// return next start
  	void						net_ImportList			( NET_Packet*   P);
 
	ICF CObject*				net_Find			( u16 ID				) const
	{
		if ( ID == u16(-1) )
			return				( 0 );
		
		return					( map_NETID[ID] );
	}

	bool						o_remove_safe		(Objects& v, CObject* O);
 	void						o_remove			( Objects&	v,  CObject*	O);
	void						o_activate			( CObject*		O		);
	void						o_sleep				( CObject*		O		);
	IC u32						o_count				()	{ return objects_active.size()+objects_sleeping.size(); };
	IC CObject*					o_get_by_iterator	(u32 _it)	{
		if (_it<objects_active.size())	return objects_active	[_it];
		else							return objects_sleeping	[_it-objects_active.size()];
	}
	bool						dump_all_objects	();

public:
			void				register_object_to_destroy	(CObject *object_to_destroy);
};

#endif //__XR_OBJECT_LIST_H__
