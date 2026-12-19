#include "impl/OpenGL/OcclusionQueryOGL.h"
#include "impl/SDL/LowLevelGraphicsSDL.h"

#include <GL/glew.h>


namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cOcclusionQueryOGL::cOcclusionQueryOGL()
{
    glGenQueriesARB(1, (GLuint *)&mlQueryId);
    mlLastSampleCount = 0;
    mbResultsAreFetched = true;
}

//-----------------------------------------------------------------------

cOcclusionQueryOGL::~cOcclusionQueryOGL()
{
    glDeleteQueriesARB(1, (GLuint *)&mlQueryId);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cOcclusionQueryOGL::Begin()
{
    glBeginQueryARB(GL_SAMPLES_PASSED_ARB, mlQueryId);
    mbResultsAreFetched = false;
}

void cOcclusionQueryOGL::End()
{
    glEndQueryARB(GL_SAMPLES_PASSED_ARB);
}

bool cOcclusionQueryOGL::FetchResults()
{
    if(mbResultsAreFetched)
    {
        return true;
    }

    //No glIsQuery first: it is one more driver call per check (slow on some drivers, AMD's
    //older GL driver in particular), and a query that was begun always exists. Should the
    //id not be a query anyway (Begin failed in the driver), the call fails and leaves the
    //value as it was, which counts as a result of no samples, as glIsQuery used to.
    GLint lAvailable = -1;
    glGetQueryObjectivARB(mlQueryId, GL_QUERY_RESULT_AVAILABLE_ARB, &lAvailable);
    if(lAvailable == -1)
    {
        mbResultsAreFetched = true;
        mlLastSampleCount = 0;
        return true;
    }
    if(lAvailable == 0)
    {
        return false;
    }

    glGetQueryObjectivARB(mlQueryId, GL_QUERY_RESULT_ARB, (GLint *)&mlLastSampleCount);

    mbResultsAreFetched = true;

    return true;
}

void cOcclusionQueryOGL::WaitForResults()
{
    if(mbResultsAreFetched)
    {
        return;
    }

    //GL_QUERY_RESULT blocks inside the driver until the result is available.
    //As in FetchResults: no glIsQuery, an id that is not a query leaves the value untouched.
    GLint lSamples = -1;
    glGetQueryObjectivARB(mlQueryId, GL_QUERY_RESULT_ARB, &lSamples);
    mlLastSampleCount = lSamples >= 0 ? lSamples : 0;

    mbResultsAreFetched = true;
}

//-----------------------------------------------------------------------

unsigned int cOcclusionQueryOGL::GetSampleCount()
{
    return mlLastSampleCount;
}

//-----------------------------------------------------------------------
}
