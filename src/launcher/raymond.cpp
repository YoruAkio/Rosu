/// https://blogs.msdn.microsoft.com/oldnewthing/20131118-00/?p=2643

#include "raymond.h"

class CCoInitialize {
public:
	CCoInitialize() : m_hr(CoInitialize(NULL)) { }
	~CCoInitialize() { if (SUCCEEDED(m_hr)) CoUninitialize(); }
	operator HRESULT() const { return m_hr; }
	HRESULT m_hr;
};

static void FindDesktopFolderView(REFIID riid, void **ppv)
{
	*ppv = NULL;

	IShellWindows *pShellWindows = NULL;
	if (FAILED(CoCreateInstance(CLSID_ShellWindows, NULL, CLSCTX_ALL, IID_PPV_ARGS(&pShellWindows))) || !pShellWindows)
		return;

	VARIANT vtLoc;
	VariantInit(&vtLoc);
	vtLoc.vt = VT_I4;
	vtLoc.lVal = CSIDL_DESKTOP;

	VARIANT vtEmpty;
	VariantInit(&vtEmpty);

	long lhwnd = 0;
	IDispatch *pdisp = NULL;
	if (SUCCEEDED(pShellWindows->FindWindowSW(&vtLoc, &vtEmpty, SWC_DESKTOP, &lhwnd, SWFO_NEEDDISPATCH, &pdisp)) && pdisp) {
		IServiceProvider *pServiceProvider = NULL;
		if (SUCCEEDED(pdisp->QueryInterface(IID_PPV_ARGS(&pServiceProvider))) && pServiceProvider) {
			IShellBrowser *pBrowser = NULL;
			if (SUCCEEDED(pServiceProvider->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&pBrowser))) && pBrowser) {
				IShellView *pView = NULL;
				if (SUCCEEDED(pBrowser->QueryActiveShellView(&pView)) && pView) {
					pView->QueryInterface(riid, ppv);
					pView->Release();
				}
				pBrowser->Release();
			}
			pServiceProvider->Release();
		}
		pdisp->Release();
	}

	pShellWindows->Release();
}

static void GetDesktopAutomationObject(REFIID riid, void **ppv)
{
	*ppv = NULL;

	IShellView *psv = NULL;
	FindDesktopFolderView(IID_PPV_ARGS(&psv));
	if (!psv)
		return;

	IDispatch *pdispView = NULL;
	if (SUCCEEDED(psv->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&pdispView))) && pdispView) {
		pdispView->QueryInterface(riid, ppv);
		pdispView->Release();
	}

	psv->Release();
}

void ShellExecuteFromExplorer(
	PCWSTR pszFile,
	PCWSTR pszParameters,
	PCWSTR pszDirectory,
	PCWSTR pszOperation,
	int nShowCmd)
{
	CCoInitialize init;

	IShellFolderViewDual *pFolderView = NULL;
	GetDesktopAutomationObject(IID_PPV_ARGS(&pFolderView));
	if (!pFolderView)
		return;

	IDispatch *pdispShell = NULL;
	if (SUCCEEDED(pFolderView->get_Application(&pdispShell)) && pdispShell) {
		IShellDispatch2 *pShellDispatch = NULL;
		if (SUCCEEDED(pdispShell->QueryInterface(IID_PPV_ARGS(&pShellDispatch))) && pShellDispatch) {
			BSTR bstrFile = SysAllocString(pszFile ? pszFile : L"");

			VARIANT vtParams;
			VariantInit(&vtParams);
			vtParams.vt = VT_BSTR;
			vtParams.bstrVal = SysAllocString(pszParameters ? pszParameters : L"");

			VARIANT vtDir;
			VariantInit(&vtDir);
			vtDir.vt = VT_BSTR;
			vtDir.bstrVal = SysAllocString(pszDirectory ? pszDirectory : L"");

			VARIANT vtOp;
			VariantInit(&vtOp);
			vtOp.vt = VT_BSTR;
			vtOp.bstrVal = SysAllocString(pszOperation ? pszOperation : L"");

			VARIANT vtShow;
			VariantInit(&vtShow);
			vtShow.vt = VT_I4;
			vtShow.lVal = nShowCmd;

			pShellDispatch->ShellExecute(bstrFile, vtParams, vtDir, vtOp, vtShow);

			SysFreeString(bstrFile);
			VariantClear(&vtParams);
			VariantClear(&vtDir);
			VariantClear(&vtOp);
			VariantClear(&vtShow);
			pShellDispatch->Release();
		}
		pdispShell->Release();
	}

	pFolderView->Release();
}
