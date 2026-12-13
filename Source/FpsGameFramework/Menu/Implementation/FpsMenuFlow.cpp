#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Menu/FpsMenuFlow.h>

void plFpsMenuFlow::Reset(plStringView sStartScreen)
{
  m_Stack.Clear();
  m_sDialog.Clear();

  if (!sStartScreen.IsEmpty())
    m_Stack.PushBack(sStartScreen);

  ++m_uiRevision;
}

void plFpsMenuFlow::Open(plStringView sScreen)
{
  if (sScreen.IsEmpty())
    return;

  const bool bHadDialog = !m_sDialog.IsEmpty();
  m_sDialog.Clear();

  if (!m_Stack.IsEmpty() && m_Stack.PeekBack() == sScreen)
  {
    if (bHadDialog)
      ++m_uiRevision;

    return;
  }

  m_Stack.PushBack(sScreen);
  ++m_uiRevision;
}

void plFpsMenuFlow::Ask(plStringView sDialog)
{
  if (m_Stack.IsEmpty() || sDialog.IsEmpty() || m_sDialog == sDialog)
    return;

  m_sDialog = sDialog;
  ++m_uiRevision;
}

bool plFpsMenuFlow::Back()
{
  if (CloseDialog())
    return true;

  if (m_Stack.GetCount() <= 1)
    return false;

  m_Stack.PopBack();
  ++m_uiRevision;
  return true;
}

bool plFpsMenuFlow::CloseDialog()
{
  if (m_sDialog.IsEmpty())
    return false;

  m_sDialog.Clear();
  ++m_uiRevision;
  return true;
}

void plFpsMenuFlow::CloseAll()
{
  if (m_Stack.IsEmpty() && m_sDialog.IsEmpty())
    return;

  m_Stack.Clear();
  m_sDialog.Clear();
  ++m_uiRevision;
}

plStringView plFpsMenuFlow::GetScreen() const
{
  return m_Stack.IsEmpty() ? plStringView() : m_Stack.PeekBack().GetView();
}

plUInt32 plFpsMenuTabs::Step(plArrayPtr<const plStringView> tabs, plStringView sCurrent, plInt32 iDirection)
{
  if (tabs.IsEmpty())
    return 0;

  const plInt32 iCount = static_cast<plInt32>(tabs.GetCount());
  plInt32 iIndex = -1;

  for (plInt32 i = 0; i < iCount; ++i)
  {
    if (tabs[i] == sCurrent)
    {
      iIndex = i;
      break;
    }
  }

  if (iIndex < 0)
    return 0;

  return static_cast<plUInt32>(((iIndex + iDirection) % iCount + iCount) % iCount);
}
