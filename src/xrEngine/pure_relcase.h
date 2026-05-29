#ifndef pure_relcaseH
#define pure_relcaseH

class ENGINE_API pure_relcase
{
private:
	int							m_ID;
public:
	template <typename class_type>
	pure_relcase		(void (xr_stdcall class_type::* function_to_bind)(CObject*))
	{
		R_ASSERT				(g_pGameLevel);
		class_type				*self = static_cast<class_type*>(this);
		g_pGameLevel->Objects.relcase_register	(
			CObjectList::RELCASE_CALLBACK (
				self,
				function_to_bind
			),
			&m_ID
		);
	}
	virtual ~pure_relcase		();
};

class ENGINE_API pure_relcase_new
{
private:
	int							m_ID;

public:
	template <typename class_type>
	pure_relcase_new(void (xr_stdcall class_type::* function_to_bind)( ))
	{
		R_ASSERT(g_pGameLevel);
		class_type* self = static_cast<class_type*>(this);
		g_pGameLevel->Objects.relcase_class_register(
			CObjectList::RELCASE_CALLBACK_CLASS(
				self,
				function_to_bind
			),
			&m_ID
		);
	}
	virtual ~pure_relcase_new();
};

#endif // pure_relcaseH
