#include "testing.h"

#include <Gain.h>

using namespace templategain;

TEST_CASE( gain_default_is_identity )
{
   CHECK( IsIdentity( GainParams{} ) );
   CHECK_NEAR( ApplyGain( 0.25, GainParams{} ), 0.25, 1e-12 );
}

TEST_CASE( gain_multiplies_and_clips )
{
   CHECK_NEAR( ApplyGain( 0.25, { 2.0f, false } ), 0.5, 1e-12 );
   CHECK_NEAR( ApplyGain( 0.75, { 2.0f, false } ), 1.0, 1e-12 );
}

TEST_CASE( gain_inverts_after_clipping )
{
   CHECK( !IsIdentity( { 1.0f, true } ) );
   CHECK_NEAR( ApplyGain( 0.75, { 2.0f, true } ), 0.0, 1e-12 );
   CHECK_NEAR( ApplyGain( 0.25, { 1.0f, true } ), 0.75, 1e-12 );
}
