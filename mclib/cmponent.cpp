//******************************************************************************************
//
//	cmponent.cp - This file contains the Component Class
//
//	MechCommander 2
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//******************************************************************************************
#ifndef CMPONENT_H
#include"cmponent.h"
#endif

#ifndef HEAP_H
#include"heap.h"
#endif

#include "platform_str.h"

#include"utilities.h"
//******************************************************************************************

const char* ComponentFormString [] = {
	"Simple",
	"Cockpit",
	"Sensors",
	"Actuator",
	"Engine",
	"HeatSink",
	"Weapon",
	"EnergyWeapon",
	"BallisticWeapon",
	"MissileWeapon",
	"Ammo",
	"JumpJet",
	"Case",
	"LifeSupport",
	"Gyroscope",
	"PowerAmplifier",
	"ECM",
	"Probe",
	"Jammer",
	"Bulk",
    NULL
};

const char* WeaponRangeString[] = {
	"short",
	"medium",
	"long"
};

MasterComponentPtr		MasterComponent::masterList = NULL;
long					MasterComponent::numComponents = 0;
long					MasterComponent::armActuatorID = 4;
long					MasterComponent::legActuatorID = 5;
long					MasterComponent::clanAntiMissileSystemID = 115;
long					MasterComponent::innerSphereAntiMissileSystemID = 106;

#define COMPONENT_NAME_START		32000
#define COMPONENT_ABBR_START		33000
//******************************************************************************************
// MASTER COMPONENT routines
//******************************************************************************************

void* MasterComponent::operator new (size_t mySize) {

	void* result = systemHeap->Malloc(mySize);
	return(result);
}

//******************************************************************************************

void MasterComponent::operator delete (void* us) {

	systemHeap->Free(us);
}

//******************************************************************************************

void MasterComponent::destroy (void) {
}

//******************************************************************************************
long MasterComponent::initEXCEL (char* dataLine, float baseSensorRange) {

	//----------------------------------------------------------
	// Component data was read in, so parse it. First, parse the
	// fields common to all components...
	char* field = strtok(dataLine, ",");

	int ammoAmount = 1;

	health = 1;
	// The data never sets the disable level and the original code left it
	// uninitialized: machines read different leftovers (an engine hit
	// shut a mech down on one machine of a LAN game and not on the
	// other). One point of damage uses up the one point of health.
	disableLevel = 1;

	masterID = atoi(field);

	cLoadString(COMPONENT_NAME_START+masterID,name,MAXLEN_COMPONENT_NAME);
	cLoadString(COMPONENT_ABBR_START+masterID,abbreviation,MAXLEN_COMPONENT_ABBREV);
	
	field = strtok(NULL, ",");
	long formIndex;
	for (formIndex = 0; ComponentFormString[formIndex] != NULL; formIndex++)
		if (strcmp(field, ComponentFormString[formIndex]) == 0)
			break;
	if (ComponentFormString[formIndex] == NULL)
		return(-1);

	if (strcmp(field, "undefined") == 0) {
		masterID = -1;
		return(NO_ERR);
	}

	form = (ComponentFormType)formIndex;
	
	field = strtok(NULL, ","); // name, ignore

	field = strtok(NULL, ",");
	size = atof(field);

	field = strtok(NULL, ",");
	float recycleTime = atof(field);
	
	field = strtok(NULL, ",");
	float heat = (unsigned long)atof(field);

	field = strtok(NULL, ","); 
	tonnage = atof( field );

	field = strtok(NULL, ",");
	float damage = atof(field);

	field = strtok(NULL, ",");
	CV = atof(field);
	
	field = strtok(NULL, ",");
	resourcePoints = atoi(field);
	
	field = strtok(NULL, ",");
	unsigned char rangeType = 255;
	S_strlwr(field);
	if (strcmp(field, "0") != 0) {
		if (strcmp(field, WeaponRangeString[WEAPON_RANGE_SHORT]) == 0)
			rangeType = WEAPON_RANGE_SHORT;
		else if (strcmp(field, WeaponRangeString[WEAPON_RANGE_MEDIUM]) == 0)
			rangeType = WEAPON_RANGE_MEDIUM;
		else if (strcmp(field, WeaponRangeString[WEAPON_RANGE_LONG]) == 0)
			rangeType = WEAPON_RANGE_LONG;
		else
			Fatal(0, " MasterComponent.initEXCEL: bad weapon range type in compbase ");
	}

	field = strtok(NULL, ",");
	for (long location = 0; location < NUM_BODY_LOCATIONS; location++) 
	{
		if ( field )
		{
			if (strcmp(field, "No") == 0)
				criticalSpacesReq[location] = -1;
			else if (strcmp(field, "Yes") == 0)
				criticalSpacesReq[location] = 0;
			else
				criticalSpacesReq[location] = atoi(field);
		}
			field = strtok(NULL, ",");

	}

	int ammoType = WEAPON_AMMO_NONE;
	if ( field )
	{
		if (strcmp(field, "1") == 0)
			ammoType = WEAPON_AMMO_LIMITED;
		else if (strcmp(field, "SRM") == 0)
			ammoType = WEAPON_AMMO_SRM;
		else if (strcmp(field, "LRM") == 0)
			ammoType = WEAPON_AMMO_LRM;
		else if (strcmp(field, "ST") == 0)
			ammoType = WEAPON_AMMO_ST;
	}

	field = strtok( NULL, "," );
	int flags = 0;
	if ( field )
		flags = atoi(field);
	
	field = strtok(NULL, ",");
	int specialEffect = 0;
	if ( field )
		specialEffect = (char)atoi(field);
	
	field = strtok(NULL, ",");
	int ammoMasterId = 0;
	if ( field )
		ammoMasterId = (char)atoi(field);
	
	switch (form) {
		case COMPONENT_FORM_SIMPLE:
			//----------------------
			// No additional data...
			break;
		case COMPONENT_FORM_COCKPIT:
			break;
		case COMPONENT_FORM_SENSOR:
			stats.sensor.range = damage * baseSensorRange;
			break;
		case COMPONENT_FORM_ECM:
			stats.ecm.effect = damage;
			field = strtok(NULL, ",");
			stats.ecm.range = recycleTime;
			break;
		case COMPONENT_FORM_JAMMER:
			stats.jammer.effect = damage;
			break;
		case COMPONENT_FORM_PROBE:
			stats.probe.effect = damage;
			break;
		case COMPONENT_FORM_ACTUATOR:
			break;
		case COMPONENT_FORM_ENGINE:
			stats.engine.rating = 0;
			break;
		case COMPONENT_FORM_HEATSINK:
			stats.heatsink.dissipation = damage;
			break;
		case COMPONENT_FORM_WEAPON_ENERGY:
		case COMPONENT_FORM_WEAPON_MISSILE:
		case COMPONENT_FORM_WEAPON_BALLISTIC:
			stats.weapon.damage = damage;
			stats.weapon.recycleTime = recycleTime;
			stats.weapon.heat = heat;
			stats.weapon.ammoAmount = 1;
			stats.weapon.ammoType = ammoType;
			stats.weapon.range = rangeType;
			stats.weapon.specialEffect = specialEffect;
			stats.weapon.ammoMasterId = ammoMasterId;
			stats.weapon.flags = ammoType == WEAPON_AMMO_ST ? WEAPON_FLAG_STREAK : 0;
			stats.weapon.ammoAmount = ammoAmount;
			break;
		case COMPONENT_FORM_AMMO:
			stats.ammo.ammoPerTon = recycleTime;
			stats.ammo.explosiveDamage = damage;
			break;
		case COMPONENT_FORM_JUMPJET:
			stats.jumpjet.rangeMod = damage;
			break;
		case COMPONENT_FORM_CASE:
			break;
		case COMPONENT_FORM_LIFESUPPORT:
			break;
		case COMPONENT_FORM_GYROSCOPE:
			break;
		case COMPONENT_FORM_POWER_AMPLIFIER:
			break;
		case COMPONENT_FORM_BULK:
			break;
		default:
			return(-2);
	}

	return(NO_ERR);
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

long MasterComponent::loadMasterList (const char* fileName, long listSize, float baseSensorRange) {

	if (masterList) 
	{
		systemHeap->Free(masterList);
		masterList = NULL;
	}

	numComponents = listSize;
	masterList = (MasterComponentPtr)systemHeap->Malloc(sizeof(MasterComponent) * numComponents);

	for (long curComponent = 0; curComponent < numComponents; curComponent++)
		masterList[curComponent].init();

	armActuatorID = -1;
	legActuatorID = -1;
	clanAntiMissileSystemID = -1;
	innerSphereAntiMissileSystemID = -1;

	//-----------------------------------------------------------------
	// All components are in one data file. Open it up, and read in the
	// comma-delimited data...
	File componentFile;
	long result = componentFile.open(fileName);
	if (result != NO_ERR)
		return(result);

	//-----------------------
	// Special Component Data
	char dataLine[512];
	long lineLength;
	

	lineLength = componentFile.readLine((MemoryPtr)dataLine, 511);

	for (long componentNum = 0; componentNum < numComponents; componentNum++) {
		//----------------------------------------
		// Read in the line from the table file...
		lineLength = componentFile.readLine((MemoryPtr)dataLine, 511);
		if (!lineLength)
			return(-1);

		masterList[componentNum].initEXCEL(dataLine, baseSensorRange);
	}

	componentFile.close();

	return(NO_ERR);
}


//---------------------------------------------------------------------------

long MasterComponent::freeMasterList (void) {

	if (masterList) 
	{
		systemHeap->Free(masterList);
		masterList = NULL;
		numComponents = 0;
	}

	return(NO_ERR);
}

//***************************************************************************

