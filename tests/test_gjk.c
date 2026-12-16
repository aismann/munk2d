/* SPDX-License-Identifier: MIT */
#include <chipmunk/chipmunk_private.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static void pre_solve(cpArbiter *arb, cpSpace *space, void *data)
{
	(void)space;
	(*(int *)data)++;
	CHECK(cpArbiterGetCount(arb) > 0);
	CHECK(fabs(cpvlengthsq(cpArbiterGetNormal(arb)) - 1) < 1e-5);
}

// A half-turn preserves the square but changes which corners the cached indices refer to.
static void half_turn(cpBool separate)
{
	cpSpace *space = cpSpaceNew();
	int calls = 0;
	cpCollisionHandler *handler = cpSpaceAddGlobalCollisionHandler(space);
	handler->preSolveFunc = pre_solve;
	handler->userData = &calls;

	cpBody *a = cpSpaceAddBody(space, cpBodyNew(1, 1));
	cpBody *b = cpSpaceAddBody(space, cpBodyNew(1, 1));
	cpBodySetPosition(a, cpv(32, 32));
	cpBodySetPosition(b, cpv(33.375, 33.375));
	cpBodySetAngle(a, CP_PI/4);
	cpBodySetAngle(b, CP_PI/4);
	cpShape *sa = cpSpaceAddShape(space, cpBoxShapeNew(a, 2, 2, 0));
	cpShape *sb = cpBoxShapeNew(b, 2, 2, 0);
	cpShapeSetSensor(sb, cpTrue);
	cpSpaceAddShape(space, sb);

	for (int i = 0; i < 4; i++) {
		if (i == 2) {
			// Center distance along a face normal changes from 1.375*sqrt(2) to 1.5*sqrt(2).
			if (separate) cpBodySetPosition(b, cpv(33.5, 33.5));
			cpBodySetAngle(b, CP_PI/4 + CP_PI);
		}
		calls = 0;
		cpSpaceStep(space, 1.0/60.0);
		cpBool overlap = i < 2 || !separate;
		CHECK(cpBBIntersects(cpShapeGetBB(sa), cpShapeGetBB(sb)));
		CHECK((cpShapesCollide(sa, sb).count > 0) == overlap);
		CHECK(calls == (overlap ? 1 : 0));
	}

	cpSpaceRemoveShape(space, sa);
	cpSpaceRemoveShape(space, sb);
	cpSpaceRemoveBody(space, a);
	cpSpaceRemoveBody(space, b);
	cpShapeFree(sa);
	cpShapeFree(sb);
	cpBodyFree(a);
	cpBodyFree(b);
	cpSpaceFree(space);
}

static void box_queries(void)
{
	cpShape *a = cpBoxShapeNew(NULL, 2, 2, 0);
	cpShape *b = cpBoxShapeNew(NULL, 2, 2, 0);
	cpShapeUpdate(a, cpTransformIdentity);
	cpShapeUpdate(b, cpTransformIdentity);
	cpContactPointSet points = cpShapesCollide(a, b);
	CHECK(points.count > 0);
	CHECK(fabs(cpvlengthsq(points.normal) - 1) < 1e-5);
	for (int i = 0; i < points.count; i++) CHECK(fabs(points.points[i].distance + 2) < 1e-5);

	// These cached pairs give (2,0) and (6,0) at x=4. Their line passes through
	// the origin but the segment does not. At x=2 the endpoint really does touch.
	struct cpContact contacts[CP_MAX_CONTACTS_PER_ARBITER];
	for (int x = 1; x <= 4; x++) {
		cpShapeUpdate(b, cpTransformTranslate(cpv(x, 0)));
		for (int rev = 0; rev < 2; rev++) {
			struct cpCollisionInfo info = cpCollide(rev ? b : a, rev ? a : b, 0x01020300, contacts);
			CHECK((info.count > 0) == (x <= 2));
			if (info.count) CHECK(fabs(cpvlengthsq(info.n) - 1) < 1e-5);
		}
	}

	// The initial edge need not be degenerate: a later GJK iteration can
	// select a collinear edge after a quarter-turn, too.
	cpShapeUpdate(b, cpTransformNew(0, -1, 1, 0, 4, 0));
	CHECK(cpCollide(a, b, 0x00010101, contacts).count == 0);
	cpShapeFree(a);
	cpShapeFree(b);
}

int main(void)
{
	half_turn(cpTrue);
	half_turn(cpFalse);
	box_queries();
	return failures != 0;
}
